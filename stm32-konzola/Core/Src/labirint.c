#include "labirint.h"
#include <stdlib.h>

typedef struct{
	uint8_t stup;
	uint8_t red;
}Blok;

static Blok stack[REDOVI * STUPCI];
static uint16_t top=0;

static void Push(uint8_t red,uint8_t stup){
	stack[top].red = red;
	stack[top].stup=stup;
	top++;

}

static Blok Pop(void){
	top--;
	return stack[top];
}

static uint32_t randomSeed = 0;
static uint32_t simpleRandom(void){
	randomSeed = randomSeed * 1664525 + 1013904223; // LCG algoritam
	return randomSeed;
}

static void Labirint_SetSize(Labirint *lab,uint8_t level){
	switch(level){
	case 1:
		lab->redovi = 4;
		lab->stupci = 6;
		break;
	case 2:
		lab->redovi = 5;
		lab->stupci = 7;
		break;
	case 3:
		lab->redovi = 5;
		lab->stupci = 8;
		break;
	case 4:
		lab->redovi = 6;
		lab->stupci = 9;
		break;
	case 5:
		lab->redovi = 6;
		lab->stupci = 10;
		break;
	case 6:
		lab->redovi = 7;
		lab->stupci = 11;
		break;
	case 7:
		lab->redovi = 7;
		lab->stupci = 12;
		break;
	case 8:
		lab->redovi = 8;
		lab->stupci = 13;
		break;
	case 9:
		lab->redovi = 8;
		lab->stupci = 14;
		break;
	case 10:
		lab->redovi = 10;
		lab->stupci = 16;
		break;
	default:
		lab->redovi = 4;
		lab->stupci = 6;
		break;
	}
	lab->blokSize=480 / lab->stupci;
	if((320/lab->redovi)<lab->blokSize){
		lab->blokSize = 320 / lab->redovi;
	}

}


void Labirint_init(Labirint *lab,uint8_t level){
	lab->level=level;
	lab->brzX=0;
	lab->brzY=0;

	Labirint_SetSize(lab, level);
	Labirint_Generiraj(lab);

	lab->ballX= lab->startStupac * lab->blokSize + lab->blokSize/2;
	lab->ballY= lab->startRed * lab->blokSize + lab->blokSize/2;


}

void Labirint_Generiraj(Labirint *lab){
	for(uint8_t r=0; r<lab->redovi; r++){
		for(uint8_t s=0;s<lab->stupci;s++){
			lab->labirint[r][s] = ZID_GORNJI | ZID_DESNI | ZID_DONJI | ZID_LIJEVI;
		}
	}

	randomSeed =HAL_GetTick();
	top=0;

	lab->startRed=0;
	lab->startStupac=0;
	lab->labirint[0][0] |=POSJECENA;
	Push(0, 0);

	uint8_t najdaljiRed=0;
	uint8_t najdaljiStupac=0;
	uint16_t maxDepth=0;
	uint16_t trenutniDepth=0;

	while(top>0){
		uint8_t red = stack[top-1].red;
		uint8_t stupac =stack[top-1].stup;

		uint8_t susjedi[4];
		uint8_t br_susjeda=0;

        if (red > 0 && !(lab->labirint[red - 1][stupac] & POSJECENA))
            susjedi[br_susjeda++] = 0; // gore
        if (stupac < lab->stupci - 1 && !(lab->labirint[red][stupac + 1] & POSJECENA))
        	susjedi[br_susjeda++] = 1; // desno
        if (red < lab->redovi - 1 && !(lab->labirint[red + 1][stupac] & POSJECENA))
        	susjedi[br_susjeda++] = 2; // dolje
        if (stupac > 0 && !(lab->labirint[red][stupac - 1] & POSJECENA))
        	susjedi[br_susjeda++] = 3; // lijevo

        if(br_susjeda >0){
        	uint8_t smjer = susjedi[simpleRandom()%br_susjeda];
        	uint8_t noviStup= stupac;
			uint8_t noviRed=red;

			switch(smjer){
				case 0:
					lab->labirint[red][stupac] &= ~ZID_GORNJI;
					noviRed--;
					lab->labirint[noviRed][noviStup] &= ~ZID_DONJI;
					break;
				case 1:
					lab->labirint[red][stupac] &= ~ZID_DESNI;
					noviStup++;
					lab->labirint[noviRed][noviStup] &= ~ZID_LIJEVI;
					break;
				case 2:
					lab->labirint[red][stupac] &= ~ZID_DONJI;
					noviRed++;
					lab->labirint[noviRed][noviStup] &= ~ZID_GORNJI;
					break;
				case 3:
					lab->labirint[red][stupac] &= ~ZID_LIJEVI;
					noviStup--;
					lab->labirint[noviRed][noviStup] &= ~ZID_DESNI;
					break;
			}
			lab->labirint[noviRed][noviStup] |= POSJECENA;
			Push(noviRed, noviStup);
			trenutniDepth++;

			if(trenutniDepth > maxDepth){
				maxDepth=trenutniDepth;
				najdaljiStupac=noviStup;
				najdaljiRed=noviRed;
			}

        }else{
        	Pop();
        	trenutniDepth--;
        }
	}

	lab->ciljStupac= najdaljiStupac;
	lab->ciljRed = najdaljiRed;

	for(uint8_t r=0; r<lab->redovi; r++){
			for(uint8_t s=0;s<lab->stupci;s++){
				lab->labirint[r][s] &= ~POSJECENA;
			}
		}




}

void Labirint_Draw(Labirint *lab){
	fillScreen(ILI9488_DARKGREY);

	for(uint8_t r=0; r<lab->redovi; r++){
				for(uint8_t s=0;s<lab->stupci;s++){
					uint16_t  x= s * lab->blokSize;
					uint16_t y= r* lab->blokSize;
					uint8_t blok = lab->labirint[r][s];

		            if (blok & ZID_GORNJI) {
		                fillRect(x, y, lab->blokSize, ZID_DEBLJINA, ILI9488_WHITE);
		            }
		            if (blok & ZID_DONJI) {
		                fillRect(x, y + lab->blokSize - ZID_DEBLJINA, lab->blokSize, ZID_DEBLJINA, ILI9488_WHITE);
		            }
		            if (blok & ZID_LIJEVI) {
		                fillRect(x, y, ZID_DEBLJINA, lab->blokSize, ILI9488_WHITE);
		            }
		            if (blok & ZID_DESNI) {
		                fillRect(x + lab->blokSize - ZID_DEBLJINA, y, ZID_DEBLJINA, lab->blokSize, ILI9488_WHITE);
		            }


				}
			}

	uint16_t gx = lab->ciljStupac * lab->blokSize;
	uint16_t gy = lab->ciljRed * lab->blokSize;

	fillRect(gx+5, gy+5, lab->blokSize -10, lab->blokSize -10, ILI9488_RED);
	FillCircle((int16_t)lab->ballX, (int16_t)lab->ballY, LOPTA, ILI9488_RED);

}

// u kojoj je celiji kuglica sad
static uint8_t TrenutniRed(Labirint *lab){
    return (uint8_t)(lab->ballY / lab->blokSize);
}
static uint8_t TrenutniStupac(Labirint *lab){
    return (uint8_t)(lab->ballX / lab->blokSize);
}

// obrisi staru, nacrtaj novu
static void CrtajKuglicu(Labirint *lab, int16_t stariX, int16_t stariY){
    // obrisi staru 
    FillCircle(stariX, stariY, LOPTA, ILI9488_DARKGREY);

    uint16_t gx = lab->ciljStupac * lab->blokSize;
    uint16_t gy = lab->ciljRed * lab->blokSize;
    fillRect(gx+5, gy+5, lab->blokSize-10, lab->blokSize-10, ILI9488_RED);

    // nacrtaj novu
    FillCircle((int16_t)lab->ballX, (int16_t)lab->ballY, LOPTA, ILI9488_RED);
}

void Labirint_Pomak(Labirint *lab, int8_t dr, int8_t ds){
    uint8_t red = TrenutniRed(lab);
    uint8_t stupac = TrenutniStupac(lab);
    uint8_t celija = lab->labirint[red][stupac];

    // provjeri zid u smjeru kretanja
    if(ds > 0 && (celija & ZID_DESNI))  return;   // desno
    if(ds < 0 && (celija & ZID_LIJEVI)) return;   // lijevo
    if(dr > 0 && (celija & ZID_DONJI))  return;   // dolje
    if(dr < 0 && (celija & ZID_GORNJI)) return;   // gore

    // granice mreze
    int noviRed = red + dr;
    int noviStupac = stupac + ds;
    if(noviRed < 0 || noviRed >= lab->redovi)    return;
    if(noviStupac < 0 || noviStupac >= lab->stupci) return;

    // spremi staru poziciju za brisanje
    int16_t stariX = (int16_t)lab->ballX;
    int16_t stariY = (int16_t)lab->ballY;

    // pomakni u centar nove celije
    lab->ballX = noviStupac * lab->blokSize + lab->blokSize/2;
    lab->ballY = noviRed * lab->blokSize + lab->blokSize/2;

    CrtajKuglicu(lab, stariX, stariY);
}

uint8_t Labirint_NaCilju(Labirint *lab){
    uint8_t red = TrenutniRed(lab);
    uint8_t stupac = TrenutniStupac(lab);
    if(red == lab->ciljRed && stupac == lab->ciljStupac){
        return 1;
    }
    return 0;
}









