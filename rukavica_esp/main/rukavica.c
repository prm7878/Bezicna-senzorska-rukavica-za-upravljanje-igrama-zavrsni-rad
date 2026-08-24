#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "flex.h"
#include "mpu.h"


static const char *TAG = "RUKAVICA";

// MAC adresa konzole
static uint8_t konzola_mac[] = {0xE0, 0x8C, 0xFE, 0x62, 0x76, 0x18};

#define PERIOD_MS   100     // koliko cesto citamo senzore i saljemo
#define STATS_MS    5000    // koliko cesto ispisujemo statistiku

// paket koji saljemo konzoli
// seq i t_slanja_us sluze za mjerenje gubitka paketa i latencije
typedef struct {
    uint32_t seq;
    uint32_t t_slanja_us;
    int flex1;
    int flex2;
    float ax;
    float ay;
    float az;
    float gx;
    float gy;
    float gz;
} sensor_data_t;

// konzola vraca natrag
typedef struct {
    uint32_t seq;
    uint32_t t_slanja_us;
} echo_t;

// brojaci za statistiku
static uint32_t st_poslano   = 0;
static uint32_t st_potvrda   = 0;   // uspjesnih esp now slanja (link layer)
static uint32_t st_greska    = 0;
static uint32_t st_echo      = 0;   // koliko se echo paketa vratilo
static int64_t  st_rtt_zbroj = 0;
static int64_t  st_rtt_min   = 0;
static int64_t  st_rtt_max   = 0;


static void on_data_sent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
    if (status == ESP_NOW_SEND_SUCCESS) {
        st_potvrda++;
    } else {
        st_greska++;
    }
}

// konzola je vraca echo  
// razlike vremena dobivamo RTT
static void on_data_recv(const esp_now_recv_info_t *recv_info, const uint8_t *data, int len) {
    if (len != sizeof(echo_t)) {
        return;
    }
    const echo_t *e = (const echo_t *)data;
    int64_t rtt = esp_timer_get_time() - (int64_t)e->t_slanja_us;   // us

    // odbaci nerealne vrijednosti, 
    if (rtt < 0 || rtt > 2000000) {
        return;
    }

    st_echo++;
    st_rtt_zbroj += rtt;
    if (st_rtt_min == 0 || rtt < st_rtt_min) st_rtt_min = rtt;
    if (rtt > st_rtt_max) st_rtt_max = rtt;
}

static void stats_task(void *arg)
{
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(STATS_MS));

        double gubitak = 0.0;
        if (st_poslano > 0) {
            gubitak = 100.0 * (st_poslano - st_echo) / st_poslano;
        }

        if (st_echo > 0) {
            ESP_LOGW(TAG, "STAT RTT: poslano=%lu echo=%lu (gubitak %.2f %%) | min=%.2f ms  avg=%.2f ms  max=%.2f ms",
                     (unsigned long)st_poslano, (unsigned long)st_echo, gubitak,
                     st_rtt_min / 1000.0,
                     (st_rtt_zbroj / (double)st_echo) / 1000.0,
                     st_rtt_max / 1000.0);
        } else {
            ESP_LOGW(TAG, "STAT RTT: poslano=%lu echo=0 (konzola ne vraca echo?)",
                     (unsigned long)st_poslano);
        }
        ESP_LOGW(TAG, "STAT TX : ok=%lu greska=%lu",
                 (unsigned long)st_potvrda, (unsigned long)st_greska);
    }
}

void app_main(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    esp_netif_init();
    esp_event_loop_create_default();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_start();

    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_STA, mac);
    ESP_LOGI(TAG, "MAC adresa rukavice: %02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    esp_now_init();
    esp_now_register_send_cb(on_data_sent);
    esp_now_register_recv_cb(on_data_recv);

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, konzola_mac, 6);
    peer.channel = 0;
    peer.encrypt = false;
    esp_now_add_peer(&peer);

    sensor_data_t data = {0};
    uint32_t seq = 0;

    flex_init();
    mpu_init();

    xTaskCreate(stats_task, "stats", 3072, NULL, 3, NULL);

    while (1) {
        flex_citaj(&data.flex1, &data.flex2);
        mpu_citaj(&data.ax, &data.ay, &data.az, &data.gx, &data.gy, &data.gz);

        data.seq         = ++seq;
        data.t_slanja_us = (uint32_t)esp_timer_get_time();  

        ESP_LOGI(TAG, "F1:%d F2:%d | az:%.2f | gx:%.1f gy:%.1f gz:%.1f",
                 data.flex1, data.flex2, data.az, data.gx, data.gy, data.gz);

        esp_now_send(konzola_mac, (uint8_t *)&data, sizeof(data));
        st_poslano++;

        vTaskDelay(pdMS_TO_TICKS(PERIOD_MS));
    }
}
