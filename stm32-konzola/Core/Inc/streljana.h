#ifndef INC_STRELJANA_H
#define INC_STRELJANA_H

#include "ili9488.h"
#include <stdlib.h>

#define W 480
#define H 320
#define IGRA_YL 30
#define IGRA_YH 300

#define MAX_META 5
#define MARKER 8
#define POGODAK_TOL 6   // tolerancija pogotka u tockama

typedef struct{
	uint16_t x;
	uint16_t y;
	uint8_t radius;
	uint16_t timer;
}Meta;

typedef struct{
	int16_t m_x;
	int16_t m_y;
	int16_t stari_m_x;
	int16_t stari_m_y;

	Meta mete[MAX_META];
	uint8_t srca;
	uint16_t hi_sc;
	uint32_t speed;
	uint32_t vrijeme;
	uint8_t gameOver;
}Marker;

void Streljana_init(Marker *m);
void Streljana_HUD(Marker *m);
void Streljana_Draw(Marker *m);
void UpdateStreljana(Marker *m);
void Streljana_MarkerCiljanje(Marker *m,int8_t dx,int8_t dy);
void Streljana_Hitac(Marker *m);
void Streljana_Meta(Marker *m);
void Streljana_DrawMarker(int16_t x,int16_t y,uint16_t boja);
void Streljana_DrawMeta(Meta *m,uint16_t boja);



#endif
