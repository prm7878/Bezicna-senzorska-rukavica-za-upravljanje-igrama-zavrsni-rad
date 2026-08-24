#include "streljana.h"
#include <stdlib.h>

void Streljana_init(Marker *m){
	m->m_x= W/2;
	m->m_y=H/2;

	m->stari_m_x= m->m_x;
	m->stari_m_y=m->m_y;

	m->srca=5;
	m->hi_sc=0;
	m->speed=1;
	m->vrijeme=0;
	m->gameOver=0;

	// bez ovoga mete zadrzavaju stare vrijednosti 
	// nevidljiva meta s timer>0 trosi srca i hvata hitac prije prave mete,
	// jer se Streljana_Hitac vraca nakon prvog pronadenog pogotka
	for(int i=0;i<MAX_META;i++){
		m->mete[i].timer  = 0;
		m->mete[i].x      = 0;
		m->mete[i].y      = 0;
		m->mete[i].radius = 0;
	}
}
void Streljana_HUD(Marker *m){
	char buffer[20];

	sprintf(buffer,"HI-SC:%d",m->hi_sc);
	ILI9488_printText(buffer, 10, 8, ILI9488_WHITE, ILI9488_DARKGREY, 2);


	for(int i=0;i<5;i++){
		uint16_t boja;
		if(i<m->srca){
			boja=ILI9488_RED;
		}else{
			boja=ILI9488_DARKGREY;
		}
		fillRect(190 + i * 22, 5, 16, 16, boja);   // preostali zivoti


	}


	sprintf(buffer,"SPEED:%d",(int)m->speed);
	ILI9488_printText(buffer, 10, IGRA_YH+5, ILI9488_WHITE, ILI9488_DARKGREY, 2);


}
void Streljana_Draw(Marker *m){
	fillScreen(ILI9488_DARKGREY);
	Streljana_HUD(m);

	drawFastHLine(0, IGRA_YL, W, ILI9488_WHITE);

	drawFastHLine(0, IGRA_YH, W, ILI9488_WHITE);

	Streljana_DrawMarker(m->m_x,m->m_y, ILI9488_GREEN);

}
void UpdateStreljana(Marker *m){
	if(m->gameOver){
		return;
	}
	m->vrijeme++;

	if(m->vrijeme %750 ==0){// 50 fps (15*50)
		m->speed++;
		char buffer[20];
		sprintf(buffer,"SPEED:%d",(int)m->speed);
		ILI9488_printText(buffer, 10, IGRA_YH+5, ILI9488_WHITE, ILI9488_DARKGREY, 2);

	}
	for(int i = 0;i<MAX_META;i++){
		if(m->mete[i].timer > 0){
			m->mete[i].timer--;

			if(m->mete[i].timer ==0){
				Streljana_DrawMeta(&m->mete[i], ILI9488_DARKGREY);
				m->srca--;


				int srce = m->srca;
				fillRect(190 + srce *22, 5, 16, 16, ILI9488_DARKGREY);

				if(m->srca ==0){
					m->gameOver =1;
					ILI9488_printText("GAME OVER", 140, 150, ILI9488_RED, ILI9488_DARKGREY, 4);
					return;
				}
			}
		}

	}
	if(m->vrijeme%100 ==0 ){
		Streljana_Meta(m);
	}

}
void Streljana_MarkerCiljanje(Marker *m,int8_t dx,int8_t dy){
	m->stari_m_x=m->m_x;
	m->stari_m_y=m->m_y;

	m->m_x +=dx;
	m->m_y +=dy;

	if(m->m_x<MARKER){
		m->m_x=MARKER;
	}
	if(m->m_x>W- MARKER){
		m->m_x=W-MARKER;
	}
	if(m->m_y<IGRA_YL+MARKER){
		m->m_y=IGRA_YL+MARKER;

	}
	if(m->m_y>IGRA_YH-MARKER){
		m->m_y=IGRA_YH-MARKER;

	}

	Streljana_DrawMarker(m->stari_m_x,m->stari_m_y, ILI9488_DARKGREY);

	Streljana_DrawMarker(m->m_x, m->m_y, ILI9488_GREEN);

}
void Streljana_Hitac(Marker *m){
	for(int i = 0;i<MAX_META;i++){
		if(m->mete[i].timer>0){
			int16_t dx= m->m_x- m->mete[i].x;
			int16_t dy = m->m_y-m->mete[i].y;

			int32_t d = dx*dx + dy*dy;
			// tolerancija dovoljno da ciljnik dodiruje metu
			int32_t r= (int32_t)m->mete[i].radius + POGODAK_TOL;

			if(d <= r*r){

				Streljana_DrawMeta(&m->mete[i],ILI9488_DARKGREY);

				m->mete[i].timer =0;
				m->hi_sc++;

				char buffer[20];
				sprintf(buffer,"HI-SC:%d", m->hi_sc);
				ILI9488_printText(buffer, 10, 8, ILI9488_WHITE, ILI9488_DARKGREY, 2);
				return;
			}
		}

	}

}
void Streljana_Meta(Marker *m){
	for(int i=0; i< MAX_META;i++){
		if(m->mete[i].timer == 0){
			m->mete[i].x = 40+(rand()%(W-80));
			m->mete[i].y = IGRA_YL+30+(rand()%(IGRA_YH-IGRA_YL-60));

			m->mete[i].radius = 10 + (rand()%20);
			m->mete[i].timer = 500 - (m->speed*30);
			if(m->mete[i].timer<120){
				m->mete[i].timer=120;
			}
			Streljana_DrawMeta(&m->mete[i], ILI9488_WHITE);
			break;
		}
	}

}
void Streljana_DrawMarker(int16_t x,int16_t y,uint16_t boja){
	drawFastHLine(x-MARKER, y, MARKER *2+1, boja);
	drawFastVLine(x, y-MARKER, MARKER*2+1,boja);


}
void Streljana_DrawMeta(Meta *m,uint16_t boja){

		FillCircle(m->x, m->y, m->radius, boja);
}
