#ifndef CONFIG_H
#define CONFIG_H

#define MAKS_TAMPON 26
#define MAKS_THREAD 64
#define ID_UZUNLUK 16

typedef enum {
	THREAD_URETICI,
	THREAD_TUKETICI 
} ThreadTuru;

typedef struct  
{
	char isim;
	int boyut;
} TamponAyar;

typedef struct {
	char id[ID_UZUNLUK];
	ThreadTuru tur;
	int girdi;
	int cikti;
	int aralik_ms;
} ThreadAyar;

typedef struct {
	TamponAyar tamponlar[MAKS_TAMPON];
	int tampon_sayisi;
	ThreadAyar threadler[MAKS_THREAD];
	int thread_sayisi;
	int sure_sn;
	int kilitlenme_modu; //mod kilitlenme satırı varsa 1 tüketiciler kilitleri tutarak çalışıyor  
}Config;

int config_oku(const char *dosya_yolu, Config *cfg);
void config_yazdir(const Config *cfg);

#endif