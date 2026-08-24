#ifndef INC_LABIRINT_H

#define INC_LABIRINT_H

#include "ili9488.h"

#define BLOK 20
#define STUPCI 16
#define REDOVI 10
#define LOPTA 8
#define ZID_DEBLJINA 2

#define ZID_GORNJI 0x01
#define ZID_DESNI 0x02
#define ZID_DONJI 0x04
#define ZID_LIJEVI 0x08
#define POSJECENA 0x10

#define START 0x10
#define CILJ 0x20

typedef struct{
	uint8_t level;
	float ballX;
	float ballY;
	float brzX;
	float brzY;
	uint8_t stupci;
	uint8_t redovi;
	uint8_t blokSize;
	uint8_t labirint[REDOVI][STUPCI];
	uint8_t startRed;
	uint8_t startStupac;
	uint8_t ciljRed;
	uint8_t ciljStupac;

}Labirint;

void Labirint_init(Labirint *lab,uint8_t level);
void Labirint_Generiraj(Labirint *lab);
void Labirint_Draw(Labirint *lab);
void Labirint_Pomak(Labirint *lab, int8_t dr, int8_t ds);
uint8_t Labirint_NaCilju(Labirint *lab);










#endif
