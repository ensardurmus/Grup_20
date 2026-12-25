#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "config.h"

static char *bosluk_temizle(char *s)
{
	while(isspace((unsigned char)*s)) s++;

	if(*s == '\0') return s;

	char *son = s + strlen(s) - 1;

	while(son > s && isspace((unsigned char)*son))
	{
		*son = '\0';
		son--;
	}
	return s;
}

static int tampon_indeks(const Config *cfg, const char *ad)
{
	if(strlen(ad) != 1) return -1;

	for (int i= 0; i<cfg->tampon_sayisi;i++)
	{
		if(cfg->tamponlar[i].isim == ad[0]) return i;
	}
	return -1;
}

static ThreadAyar *thread_bul_veya_ekle(Config *cfg, const char *id)
{
	for(int i=0; i<cfg->thread_sayisi;i++)
	{
		if(strcmp(cfg->threadler[i].id, id) == 0) return &cfg->threadler[i];
	}

	if(cfg->thread_sayisi >= MAKS_THREAD) return NULL;
	if((id[0] != 'P' && id[0] != 'C') || strlen(id) < 2 || strlen(id) >= ID_UZUNLUK)
	{return NULL;}

	ThreadAyar *t = &cfg->threadler[cfg->thread_sayisi];
	cfg->thread_sayisi++;
	
	strcpy(t->id,id);
	t->tur = (id[0] == 'P') ? THREAD_URETICI : THREAD_TUKETICI;
	t->girdi = -1;
	t->cikti = -1;
	t->aralik_ms = 0;
	return t;
}

static int tampon_satiri(Config *cfg, const char *satir, int satir_no)
{
	char isim;
	int boyut;

	if(cfg->tampon_sayisi >= MAKS_TAMPON)
	{
		fprintf(stderr, "Satır %d: en fazla %d tampon tanımlanabilir\n.", satir_no, MAKS_TAMPON);
		return -1;
	}

	if(sscanf(satir, "%c[%d]", &isim, &boyut) !=2 || !isupper((unsigned char)isim) || boyut <= 0)
	{
		fprintf(stderr, "Satır %d: geçersiz tampon tanımı: %s\n", satir_no, satir);
		return -1;
	}

	cfg->tamponlar[cfg->tampon_sayisi].isim = isim;
	cfg->tamponlar[cfg->tampon_sayisi].boyut = boyut;
	cfg->tampon_sayisi++;
	return 0;

}

static int baglanti_satiri(Config *cfg, char *satir, int satir_no)
{
	char *parca[3];
	int n = 0;
	char *kalan;

	char *p = strtok_r(satir,">",&kalan);
	while(p!=NULL)
	{
		if(n==3)
		{
			fprintf(stderr, "Satır %d: bağlantıda en fazla 3 parca olabilir\n", satir_no);
			return -1;
		}
		parca[n] = bosluk_temizle(p);
		n++;
		p = strtok_r(NULL, ">",&kalan);
	}

	ThreadAyar *t = NULL;
	int giris=-1,cikis=-1;

	if(n==2 && tampon_indeks(cfg, parca[1]) !=-1)
	{
		t = thread_bul_veya_ekle(cfg,parca[0]);
		cikis=tampon_indeks(cfg,parca[1]);
	}else if(n==2 && tampon_indeks(cfg, parca[0]) !=-1)
	{
		t = thread_bul_veya_ekle(cfg, parca[1]);
		giris = tampon_indeks(cfg,parca[0]);
	}
	else if(n==3){
		giris = tampon_indeks(cfg,parca[0]);
		t=thread_bul_veya_ekle(cfg,parca[1]);
		cikis = tampon_indeks(cfg,parca[2]);
		if(giris == -1 || cikis == -1 || (t && t->tur != THREAD_TUKETICI)) t = NULL;

	}

	if(t == NULL)
	{
		fprintf(stderr, "Satır %d: geçersiz bağlantı (tanımsız tampon ya da hatalı thread adı) \n", satir_no );
		return -1;
	}

	if(giris != -1) t-> girdi = giris;
	if(cikis != -1) t-> cikti = cikis;
	return 0;
}

static int zamanlama_satiri(Config *cfg, const char *satir, int satir_no)
{
	char id[ID_UZUNLUK];
	int aralik;

	if(sscanf(satir, "%15[^:]:%d", id, &aralik) != 2 || aralik <= 0) {
		fprintf(stderr, "Satir %d: gecersiz zamanlama: %s\n",satir_no, satir);
		return -1;
	}
	ThreadAyar *t = thread_bul_veya_ekle(cfg, bosluk_temizle(id));
	if(t == NULL)
	{
		fprintf(stderr, "Satir %d: gecersiz thread adi: %s\n", satir_no,id);
		return -1;
	}

	t->aralik_ms = aralik;
	return 0;
}

static int dogrula(const Config *cfg)
{
	int hata = 0;
	if(cfg->tampon_sayisi == 0)
	{
		fprintf(stderr, "Hata: hic tampon tanimlanmamis\n");
		hata = 1;
	}
	if(cfg->sure_sn <= 0)
	{
		fprintf(stderr, "Hata: calisma suresi tanimlanmamis yad a gecersiz\n");
		hata = 1;
	}
	if(cfg->thread_sayisi < 3)
	{
		fprintf(stderr, "Hata: en az 3 thread gerekli su an elde olan thread sayisi : %d\n", cfg->thread_sayisi);
		hata = 1;
	}

	for(int i=0; i<cfg->thread_sayisi; i++){
		const ThreadAyar *t = &cfg->threadler[i];
		if(t->aralik_ms <= 0)
		{
			fprintf(stderr, "Hata: %s icin zamanlama verilmemis\n", t->id);
			hata = 1;
		}
		if(t->tur == THREAD_URETICI && t->cikti == -1)
		{
			fprintf(stderr, "Hata: %s hicbir zaman tampona gitmiyor\n", t->id);
			hata = 1;
		}
		if(t->tur == THREAD_TUKETICI && t->girdi == -1)
		{
			fprintf(stderr, "Hata: tuketici %s hicbir zaman tampondan tuketmiyor\n", t->id);
			hata = 1;
		}
	}
	return hata ? -1 : 0;
}

int config_oku(const char *dosya_yolu, Config *cfg) {
	FILE *f = fopen(dosya_yolu, "r");
	if(f ==NULL) {
		perror(dosya_yolu);
		return -1;
	}

	memset(cfg, 0, sizeof(*cfg));

	char ham[256];
	int satir_no = 0;
	int hata = 0;

	while (fgets(ham, sizeof(ham), f) != NULL) {
		satir_no++;

		char *yorum = strstr(ham, "//");
		if(yorum != NULL) *yorum = '\0';

		char *satir = bosluk_temizle(ham);
		if(*satir == '\0') continue;

		int sonuc;
		if(strchr(satir, '[') != NULL) {
			sonuc = tampon_satiri(cfg,satir,satir_no);
		}else if(strncmp(satir, "t:", 2) == 0){
			if(sscanf(satir,"t:%d", &cfg->sure_sn) != 1 || cfg->sure_sn <= 0) {
				fprintf(stderr, "Satir %d: gecersiz sure : %s\n", satir_no, satir);
				sonuc = -1;
			}else{
				sonuc = 0;
			}
			
		}else if(strchr(satir, '>') != NULL)
			{
				sonuc = baglanti_satiri(cfg, satir,satir_no);
		}else if(strchr(satir, ':') != NULL){
			sonuc = zamanlama_satiri(cfg,satir,satir_no);
		}else {
			sonuc = fprintf(stderr, "Satir %d: taninmayan satir: %s\n",satir_no,satir);
			sonuc = -1;
		}

		if(sonuc != 0) hata = 1;

	}
	fclose(f);
	if(!hata && dogrula(cfg) != 0) hata = 1;
	return hata ? -1 : 0;
}

void config_yazdir(const Config *cfg)
{
	printf("--------------YAPILANDIRMA--------------");
	printf("Calisma suresi : %d sn\n", cfg->sure_sn);

	for(int i=0; i< cfg->tampon_sayisi; i++){
		printf("Tampon %c: boyut %d\n", cfg->tamponlar[i].isim, cfg->tamponlar[i].boyut);

	}

	for(int i=0;i<cfg->thread_sayisi;i++){
		const ThreadAyar *t = &cfg->threadler[i];
		char girdi = (t->girdi >= 0) ? cfg->tamponlar[t->girdi].isim : '-';
		char cikti = (t->cikti >= 0) ? cfg->tamponlar[t->cikti].isim : '-';
		printf("%-4s %-9s girdi = %c cikti = %c aralik = %d ms\n",
		t->id,
		(t->tur == THREAD_URETICI) ? "URETICI" : "TUKETICI",
		girdi,cikti,t->aralik_ms);
	}
	printf("----------------------\n");
}