# Bežična senzorska rukavica za upravljanje igrama

Završni rad — Sveučilište u Rijeci, Tehnički fakultet
Sveučilišni prijediplomski studij računarstva
Mentor: prof. dr. sc. Mladen Tomić

Sustav u kojem korisnik pokretima ruke i savijanjem prstiju upravlja igrama
prikazanima na TFT zaslonu.

## Arhitektura

Sustav čine tri odvojene cjeline.

**Rukavica** nosi dva senzora savijanja i inercijski senzor MPU-6050, a
upravlja ju mikroupravljač ESP32. Deset puta u sekundi očita sve senzore i
sirova očitanja pošalje bežično protokolom ESP-NOW. Rukavica ništa ne tumači
niti odlučuje — samo čita i šalje.

**Konzola** je drugi ESP32 i jedino mjesto na kojem se očitanja tumače. Ona
provodi kalibraciju senzora, prepoznaje savijanje prstiju i nagib ruke te ih
pretvara u upravljačke naredbe. Zato se ponašanje sustava mijenja izmjenom
samo tog jednog programa, bez diranja rukavice.

**Igraća jedinica** je mikroupravljač STM32L476RG na pločici Nucleo-64. Prima
gotove naredbe serijskom vezom UART i brine se samo za igre i prikaz na
zaslonu razlučivosti 480 × 320. Na njoj su izvedene dvije igre, labirint i
streljana, te vlastiti upravljački program za zaslon.

Podjela je namjerna: obrada senzora i iscrtavanje nikada se ne natječu za isti
procesor, a nosivi dio ostaje najjednostavniji mogući.

## Sadržaj repozitorija

- `rukavica_esp/` — ESP-IDF, očitavanje senzora i slanje
- `konzola_esp/` — ESP-IDF, kalibracija, detekcija gesta, veza sa STM32
- `stm32-konzola/` — STM32CubeIDE, igre i upravljački program zaslona

## Sklopovlje

**Rukavica** (ESP32 DevKitC)

- flex senzor 1 → GPIO34, u naponskom djelitelju
- flex senzor 2 → GPIO35, u naponskom djelitelju
- MPU-6050 → SDA GPIO21, SCL GPIO22

Korišteni su ulazi jedinice ADC1 jer ADC2 dijeli sklopovlje s Wi-Fi
primopredajnikom i ne radi pouzdano dok je bežična veza aktivna.

**Konzola** (ESP32 DevKitC)

- UART2 prema STM32: TX GPIO25, RX GPIO26

**Igraća jedinica** (Nucleo-64, STM32L476RG)

- PA10 — prijam naredbi s konzole (USART1)
- PA9 — potvrda obrade prema konzoli (USART1)
- PA5, PA6, PA7 — SPI1 s DMA prijenosom prema zaslonu
- PC0–PC3 — RST, CS, DC i osvjetljenje zaslona
- PA2, PA3 — dijagnostika preko ST-LINK-a (USART2)

Sve pločice rade na 3,3 V pa je izravno spajanje dopušteno. Zajednička masa je
obavezna.

## Prevođenje i programiranje

Za ESP32 je potrebno prethodno učitati okruženje ESP-IDF:

```
cd rukavica_esp
idf.py -p COMx flash monitor
```

Isto vrijedi za `konzola_esp`. Projekt `stm32-konzola` otvara se u
STM32CubeIDE, pa *Build* i *Run*.

## Komunikacijski protokol

Rukavica konzoli šalje paket sa svojim rednim brojem, vremenom slanja, dvama
očitanjima senzora savijanja te ubrzanjem i kutnom brzinom po tri osi.

Konzola igraćoj jedinici u izborniku šalje jednobajtne naredbe: `'1'` gore,
`'3'` dolje, `'2'` potvrda i `'0'` povratak. U igri šalje okvir od tri bajta —
prvi nosi oznaku `0x80` i zastavice okidanja i povratka, a druga dva pomak
ciljnika po osima, kodiran s pomakom +40.

Najviši bit prvog bajta razlikuje okvir od jednobajtne naredbe, a kodiranje s
pomakom osigurava da pomaci nikada ne poprime oblik te oznake. Tok bajtova se
zato može jednoznačno raščlaniti i nakon gubitka sinkronizacije.

Igraća jedinica nakon obrade i iscrtavanja vraća potvrdni bajt `0xAA`. On ne
sudjeluje u upravljanju nego služi mjerenju latencije.

## Kalibracija senzora savijanja

Korišteni senzori mijenjaju otpor u suprotnim smjerovima.
Vrijednost mirovanja pomiče im se ovisno o tome kako je
rukavica navučena. Fiksni prag detekcije zbog toga nije upotrebljiv.

Umjesto njega konzola pri pokretanju iz prvih deset paketa izračuna referentnu
vrijednost mirovanja za svaki senzor, a savijanje prepoznaje po apsolutnom
odstupanju od nje. Uporabom apsolutne vrijednosti orijentacija senzora postaje nebitna.

Ponovna kalibracija bez ponovnog pokretanja izvodi se držanjem oba prsta
savijenima tri sekunde, nakon čega se prsti isprave.

## Korišteni alati

ESP-IDF v6.0.1 s operacijskim sustavom FreeRTOS te STM32CubeIDE sa
STM32CubeMX i bibliotekom HAL. Upravljački program za ILI9488 pisan je za
potrebe ovog rada.

## Upravljački program zaslona

Datoteke `stm32-konzola/Core/Src/ili9488.c` i `Core/Inc/ili9488.h` nisu pisane
za potrebe ovog rada. Preuzete su iz otvorenog projekta TFT_ILI9488 autora
Timofeja Grigorjeva (https://github.com/timagr615/TFT_ILI9488), objavljenog pod
licencijom MIT, i zadržavaju izvorno zaglavlje s podatkom o autoru.

Za potrebe ovog rada program je izmijenjen na četiri načina:

- svi prijenosi prema zaslonu prebačeni su s blokirajućeg slanja na prijenos
  izravnim pristupom memoriji, uz zastavicu koju postavlja povratna funkcija
- iz petlje ispune pravokutnika uklonjen je dijagnostički ispis koji se izvodio
  pri svakom prijenosu
- iscrtavanje znaka napisano je iznova tako da se cijeli znak složi u
  međuspremnik i pošalje jednim prijenosom, umjesto crtanja točku po točku;
  pritom je ispravljeno i odsijecanje ruba za vodoravnu orijentaciju
- dodane su operacije za obris i ispunu kruga, potrebne za mete u streljani

Sve ostalo u repozitoriju pisano je za potrebe ovog rada.

## Primjeri rada sustava

Igra 1 - Labirint:https://youtube.com/shorts/Liyeo56Gmxk?feature=share

Igra 2 - Streljana/Shooting Range:https://youtube.com/shorts/oBdtq7H3BV8?feature=share
