
#ifndef INC_IGRA_H_

#define INC_IGRA_H_


#include "ili9488.h"
#include "labirint.h"
#include "streljana.h"


#define MENI_BROJ_IGARA 2      // labirint, streljana

typedef enum{
	STANJE_MENI,
	STANJE_LABIRINT,
	STANJE_STRELJANA
}IgraStanja;

typedef struct {
	IgraStanja trenutno;
	uint8_t meniSelect;
	Labirint lab;
	Marker s;
}Igra;

void Igra_init(Igra *igra);
void Meni_Draw(Igra *igra);
void Meni_DrawSelect(Igra *igra, uint8_t stariSelect);
void Meni_Navigacija_Gore(Igra *igra);
void Meni_Navigacija_Dolje(Igra *igra);
void Meni_Select(Igra *igra);

#endif
