#include "igra.h"

static const char *MENI_IMENA[MENI_BROJ_IGARA] = {
	"LABIRINT",
	"STRELJANA"
};

static uint16_t Meni_Y(uint8_t i){
	return 120 + (i * 60);
}

void Igra_init(Igra *igra){
	igra->trenutno=STANJE_MENI;
	igra->meniSelect=0;

}

void Meni_Draw(Igra *igra){
	fillScreen(ILI9488_DARKGREY);

	ILI9488_printText("TESTNE IGRE", 140, 30, ILI9488_BLUE, ILI9488_DARKGREY, 3);

	for(uint8_t i=0;i<MENI_BROJ_IGARA;i++){
		uint16_t boja;
		if(i== igra->meniSelect){
			boja=ILI9488_GREEN;
		}else{
			boja=ILI9488_WHITE;
		}

		ILI9488_printText((char *)MENI_IMENA[i], 100, Meni_Y(i), boja, ILI9488_DARKGREY, 3);
	}
}

void Meni_DrawSelect(Igra *igra, uint8_t stariSelect){

	if(stariSelect < MENI_BROJ_IGARA){
		ILI9488_printText((char *)MENI_IMENA[stariSelect], 100, Meni_Y(stariSelect),
		                  ILI9488_WHITE, ILI9488_DARKGREY, 3);
	}

	if(igra->meniSelect < MENI_BROJ_IGARA){
		ILI9488_printText((char *)MENI_IMENA[igra->meniSelect], 100, Meni_Y(igra->meniSelect),
		                  ILI9488_GREEN, ILI9488_DARKGREY, 3);
	}
}

void Meni_Navigacija_Dolje(Igra *igra){
	uint8_t stariSelect = igra->meniSelect;
	igra->meniSelect++;
	if(igra->meniSelect >= MENI_BROJ_IGARA){
		igra->meniSelect = 0;
	}
	Meni_DrawSelect(igra, stariSelect);
}

void Meni_Navigacija_Gore(Igra *igra){
	uint8_t stariSelect = igra->meniSelect;
	if(igra->meniSelect == 0){
		igra->meniSelect = MENI_BROJ_IGARA - 1; 
	}
	else{
		igra->meniSelect--;
	}
	Meni_DrawSelect(igra, stariSelect);
}

void Meni_Select(Igra *igra){
	switch(igra->meniSelect){
	case 0:
		igra->trenutno=STANJE_LABIRINT;
		Labirint_init(&igra->lab, 10);
		Labirint_Draw(&igra->lab);
		break;
	case 1:
		igra->trenutno=STANJE_STRELJANA;
		Streljana_init(&igra->s);
		Streljana_Draw(&igra->s);
		break;
	}

}
