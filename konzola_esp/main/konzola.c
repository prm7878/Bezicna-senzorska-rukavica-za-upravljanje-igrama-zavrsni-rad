#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "esp_timer.h"
#include <math.h>

static const char *TAG = "KONZOLA";

#define STM32_UART_NUM UART_NUM_2
#define STM32_TX_PIN   25
#define STM32_RX_PIN   26
#define UART_BAUD_RATE 115200

#define NAGIB_PRAG     0.5f


#define FLEX_DELTA        90    // odstupanje od baseline 
#define FLEX_OTPUST       54    // odstupanje za OTPUSTANJE (histereza, 60% od DELTA)
#define FLEX_ALFA         0.005f // polagana prilagodba baselinea (konstanta ~20 s)
#define KALIB_UZORAKA     10    // uzoraka za baseline (10 x 100 ms = 1 s)
#define REKALIB_MS        3000  // oba prsta savijena ovoliko dugo je rekalibracija
#define REKALIB_PAUZA_MS  1000  // vrijeme da korisnik ispruzi prste

// analogno upravljanje ciljnikom u igri
#define DEADZONE       0.08f   // ispod ovog nagiba ciljnik miruje
#define GAIN           25.0f   // osjetljivost ciljnika
#define MAX_POMAK      40      // max pomak po paketu

// mjerenje latencije
#define STM32_ACK      0xAA    // bajt koji STM32 vraca nakon obrade + iscrtavanja
#define STATS_MS       5000    // koliko cesto ispisujemo statistiku

typedef struct {
    uint32_t seq;          // redni broj paketa (za detekciju gubitaka)
    uint32_t t_slanja_us;  // esp_timer na rukavici u trenutku ocitanja senzora
    int flex1;
    int flex2;
    float ax;
    float ay;
    float az;
    float gx;
    float gy;
    float gz;
} sensor_data_t;

// paket koji vracamo rukavici za racunanjew RTT
typedef struct {
    uint32_t seq;
    uint32_t t_slanja_us;  // vracamo nepromijenjeno
} echo_t;

// stanje konzole 
typedef enum { K_MENI, K_IGRA } KonzolaStanje;
static KonzolaStanje stanje = K_MENI;


static int flex1_bio = 0;
static int flex2_bio = 0;

// stanje kalibracije
static float base1 = 0.0f, base2 = 0.0f;
static int kalibriran = 0;
static int kal_preostalo = KALIB_UZORAKA;
static long kal_zbroj1 = 0, kal_zbroj2 = 0;
static int64_t kal_pauza_do = 0;   
static int64_t oba_savijena_od = 0;

// za statistiku
static uint32_t st_primljeno = 0;      // esp now paketa primljeno
static uint32_t st_izgubljeno = 0;     // rupe u seq broju
static uint32_t st_zadnji_seq = 0;
static uint32_t st_poslano_stm = 0;    // poruka poslano 
static uint32_t st_ack = 0;            // ack primljeno
static uint32_t st_hitac = 0;          // akcija prstom 1
static uint32_t st_nazad = 0;          // akcija prstom 2
static uint32_t st_select = 0;         // select u meniju
static int64_t  st_ack_zbroj = 0;
static int64_t  st_ack_min = 0;
static int64_t  st_ack_max = 0;
static volatile int64_t t_zadnjeg_slanja = 0;

static uint8_t rukavica_mac[6];
static int rukavica_poznata = 0;

// iz razlike do ack se vidi koliko je stm trosio na obradu i crtanje
static void posalji_stm32(const uint8_t *buf, int len)
{
    t_zadnjeg_slanja = esp_timer_get_time();
    uart_write_bytes(STM32_UART_NUM, (const char *)buf, len);
    st_poslano_stm++;
}

static int64_t zadnje_slanje = 0;
static void posalji_komandu(char komanda) {
    int64_t sad = esp_timer_get_time() / 1000;
    if (sad - zadnje_slanje < 300) {
        return;
    }
    zadnje_slanje = sad;
    posalji_stm32((const uint8_t *)&komanda, 1);
    ESP_LOGI(TAG, "MENI -> '%c'", komanda);
}

// frame za igru - 3 bajta
// bajt0: 1 0 0 0 0 0 B F   (high bit = marker, F=hitac, B=nazad)
// bajt1: dx + 40
// bajt2: dy + 40
static void posalji_igra(int dx, int dy, int fire, int back) {
    if (dx >  MAX_POMAK) dx =  MAX_POMAK;
    if (dx < -MAX_POMAK) dx = -MAX_POMAK;
    if (dy >  MAX_POMAK) dy =  MAX_POMAK;
    if (dy < -MAX_POMAK) dy = -MAX_POMAK;

    uint8_t frame[3];
    frame[0] = 0x80;
    if (fire) frame[0] |= 0x01;
    if (back) frame[0] |= 0x02;
    frame[1] = (uint8_t)(dx + 40);
    frame[2] = (uint8_t)(dy + 40);

    posalji_stm32(frame, 3);
}

// jednom aktivan prst ostaje aktivan dok ne padne ispod nizeg praga
static int flex_aktivan(int vrijednost, float baseline, int bio_aktivan)
{
    float odstupanje = fabsf((float)vrijednost - baseline);
    if (bio_aktivan) {
        return odstupanje > FLEX_OTPUST;
    }
    return odstupanje > FLEX_DELTA;
}

// polagano povlacenje baselinea prema trenutnom ocitanju dok je prst ispruzen
// zamrznuto dok je gesta aktivna, pa savijanje ne moze povuci baseline za sobom
// alfa 0.005 pri uzorkovanju od 100 ms daje vremensku konstantu od oko 20 s
static void prilagodi_baseline(float *baseline, int vrijednost, int aktivan)
{
    if (aktivan) {
        return;
    }
    float odstupanje = fabsf((float)vrijednost - *baseline);
    if (odstupanje >= FLEX_OTPUST) {
        return;
    }
    *baseline += FLEX_ALFA * ((float)vrijednost - *baseline);
}

// skupljanje uzoraka za novu referentnu vrijednost
static void pokreni_kalibraciju(int64_t pauza_ms)
{
    kal_pauza_do   = (pauza_ms > 0) ? (esp_timer_get_time() / 1000 + pauza_ms) : 0;
    kal_preostalo  = KALIB_UZORAKA;
    kal_zbroj1     = 0;
    kal_zbroj2     = 0;
    kalibriran     = 0;
    flex1_bio      = 0;
    flex2_bio      = 0;
    oba_savijena_od = 0;
}

static void on_data_recv(const esp_now_recv_info_t *recv_info, const uint8_t *data, int len) {
    if (len != sizeof(sensor_data_t)) {
        return;
    }
    sensor_data_t *d = (sensor_data_t *)data;
    int64_t sada_ms = esp_timer_get_time() / 1000;

   
    st_primljeno++;
    if (st_zadnji_seq != 0 && d->seq > st_zadnji_seq + 1) {
        st_izgubljeno += (d->seq - st_zadnji_seq - 1);
    }
    st_zadnji_seq = d->seq;

    // vrati echo da  moze izmjeriti RTT
    if (!rukavica_poznata) {
        memcpy(rukavica_mac, recv_info->src_addr, 6);
        esp_now_peer_info_t peer = {};
        memcpy(peer.peer_addr, rukavica_mac, 6);
        peer.channel = 0;
        peer.encrypt = false;
        esp_now_add_peer(&peer);
        rukavica_poznata = 1;
        ESP_LOGW(TAG, "Rukavica: %02X:%02X:%02X:%02X:%02X:%02X",
                 rukavica_mac[0], rukavica_mac[1], rukavica_mac[2],
                 rukavica_mac[3], rukavica_mac[4], rukavica_mac[5]);
    }
    echo_t echo = { .seq = d->seq, .t_slanja_us = d->t_slanja_us };
    esp_now_send(rukavica_mac, (uint8_t *)&echo, sizeof(echo));

    // pauza za ispruziti prste
    if (kal_pauza_do != 0) {
        if (sada_ms < kal_pauza_do) {
            return;
        }
        kal_pauza_do = 0;
        ESP_LOGW(TAG, "KALIBRACIJA: mjerim mirovanje, ne micite prste...");
    }

    // skupljanje uzoraka za referentnu vrijednost mirovanja
    if (kal_preostalo > 0) {
        kal_zbroj1 += d->flex1;
        kal_zbroj2 += d->flex2;
        kal_preostalo--;
        if (kal_preostalo == 0) {
            base1 = (float)kal_zbroj1 / KALIB_UZORAKA;
            base2 = (float)kal_zbroj2 / KALIB_UZORAKA;
            kalibriran = 1;
            ESP_LOGW(TAG, "KALIBRIRANO: base1=%d base2=%d | okidanje na odstupanje > %d",
                     (int)base1, (int)base2, FLEX_DELTA);
        }
        return;
    }
    if (!kalibriran) {
        return;
    }

    // savijen prst 
    int flex1_sad = flex_aktivan(d->flex1, base1, flex1_bio);
    int flex2_sad = flex_aktivan(d->flex2, base2, flex2_bio);

    // polagana prilagodba vrijednosti mirovanja
    // senzor se u rukavici tijekom nosenja pomakne, pa bi fiksni baseline
    // s vremenom odstupio vise od praga otpustanja i detekcija bi ostala zaglavljena
    prilagodi_baseline(&base1, d->flex1, flex1_sad);
    prilagodi_baseline(&base2, d->flex2, flex2_sad);

    // rekalibracija
    if (flex1_sad && flex2_sad) {
        if (oba_savijena_od == 0) {
            oba_savijena_od = sada_ms;
        } else if (sada_ms - oba_savijena_od >= REKALIB_MS) {
            ESP_LOGW(TAG, "REKALIBRACIJA -> ISPRUZI PRSTE");
            pokreni_kalibraciju(REKALIB_PAUZA_MS);
            return;
        }
        flex1_bio = flex1_sad;
        flex2_bio = flex2_sad;
        return;
    }
    oba_savijena_od = 0;

    if (stanje == K_MENI) {
        // navigacija nagibom
        if (d->ay > NAGIB_PRAG) {
            posalji_komandu('1');        // gore
        }
        else if (d->ay < -NAGIB_PRAG) {
            posalji_komandu('3');        // dolje
        }
        // select na savijaj prsta 1 (rising edge)
        if (flex1_sad && !flex1_bio) {
            st_select++;
            ESP_LOGI(TAG, "AKCIJA #%lu: SELECT (flex1=%d base=%d odstupanje=%d)",
                     (unsigned long)st_select, d->flex1, (int)base1,
                     (int)fabsf((float)d->flex1 - base1));
            posalji_komandu('2');
            stanje = K_IGRA;             // usli smo u igru
        }
    }
    else {  
        // pomak ciljnika iz nagiba
        int dx = 0;
        int dy = 0;
        if (d->ax > DEADZONE || d->ax < -DEADZONE) {
            dx = (int)(-d->ax * GAIN);
        }
        if (d->ay > DEADZONE || d->ay < -DEADZONE) {
            dy = (int)(-d->ay * GAIN);   // minus: nagib gore = ciljnik gore
        }

        int fire = (flex1_sad && !flex1_bio);   // prst 1 = pucanj
        int back = (flex2_sad && !flex2_bio);   // prst 2 = nazad

        if (fire) {
            st_hitac++;
            ESP_LOGI(TAG, "AKCIJA #%lu: HITAC (flex1=%d base=%d odstupanje=%d)",
                     (unsigned long)st_hitac, d->flex1, (int)base1,
                     (int)fabsf((float)d->flex1 - base1));
        }
        if (back) {
            st_nazad++;
            ESP_LOGI(TAG, "AKCIJA #%lu: NAZAD (flex2=%d base=%d odstupanje=%d)",
                     (unsigned long)st_nazad, d->flex2, (int)base2,
                     (int)fabsf((float)d->flex2 - base2));
        }

        if (back) {
            // posalji nazad kao 0
            uint8_t c = '0';
            posalji_stm32(&c, 1);
            stanje = K_MENI;
        } else {
            posalji_igra(dx, dy, fire, 0);  
        }
    }

    flex1_bio = flex1_sad;
    flex2_bio = flex2_sad;
}

// ceka ack od stm i mjeri koliko je proslo od slanja
static void ack_task(void *arg)
{
    uint8_t b;
    while (1) {
        int n = uart_read_bytes(STM32_UART_NUM, &b, 1, portMAX_DELAY);
        if (n == 1 && b == STM32_ACK) {
            int64_t t0 = t_zadnjeg_slanja;
            if (t0 != 0) {
                int64_t dt = esp_timer_get_time() - t0;   // us
                st_ack++;
                st_ack_zbroj += dt;
                if (st_ack_min == 0 || dt < st_ack_min) st_ack_min = dt;
                if (dt > st_ack_max) st_ack_max = dt;
                t_zadnjeg_slanja = 0;   // jedan ACK po poruci
            }
        }
    }
}

static void stats_task(void *arg)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(STATS_MS));

        double gubitak = 0.0;
        uint32_t ukupno = st_primljeno + st_izgubljeno;
        if (ukupno > 0) gubitak = 100.0 * st_izgubljeno / ukupno;

        ESP_LOGW(TAG, "STAT ESP-NOW : primljeno=%lu izgubljeno=%lu (%.2f %%)",
                 (unsigned long)st_primljeno, (unsigned long)st_izgubljeno, gubitak);

        if (st_ack > 0) {
            ESP_LOGW(TAG, "STAT UART+STM: poslano=%lu ack=%lu | min=%.2f ms  avg=%.2f ms  max=%.2f ms",
                     (unsigned long)st_poslano_stm, (unsigned long)st_ack,
                     st_ack_min / 1000.0,
                     (st_ack_zbroj / (double)st_ack) / 1000.0,
                     st_ack_max / 1000.0);
        } else {
            ESP_LOGW(TAG, "STAT UART+STM: poslano=%lu ack=0 (STM32 ne salje ACK?)",
                     (unsigned long)st_poslano_stm);
        }

        if (kalibriran) {
            ESP_LOGW(TAG, "STAT FLEX    : base1=%d base2=%d delta=%d | select=%lu hitac=%lu nazad=%lu",
                     (int)base1, (int)base2, FLEX_DELTA,
                     (unsigned long)st_select, (unsigned long)st_hitac, (unsigned long)st_nazad);
        }
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    uart_config_t uart_config = {
        .baud_rate = UART_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
    };
    uart_param_config(STM32_UART_NUM, &uart_config);
    uart_set_pin(STM32_UART_NUM, STM32_TX_PIN, STM32_RX_PIN, -1, -1);
    uart_driver_install(STM32_UART_NUM, 256, 0, 0, NULL, 0);

    esp_netif_init();
    esp_event_loop_create_default();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_start();

    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    ESP_LOGI(TAG, "MAC konzole: %02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    esp_now_init();
    esp_now_register_recv_cb(on_data_recv);

    pokreni_kalibraciju(0);   // baseline se uzima iz prvih paketa

    xTaskCreate(ack_task,   "ack",   3072, NULL, 10, NULL);
    xTaskCreate(stats_task, "stats", 3072, NULL,  3, NULL);

    ESP_LOGW(TAG, "Konzola ceka podatke... DRZI PRSTE ISPRUZENE prvih sekundu (kalibracija)");
}
