//config.h
//yapılandırma dosyasından okunan bilgiyi bellekte nasıl tuttuğumuzu burada tanımlıyoruz

#ifndef CONFIG_H
#define CONFIG_H

//dizilerin en fazla kaç eleman alacağını sabitlerle belirledik malloc gerekmiyor
#define MAKS_TAMPON 26
#define MAKS_THREAD 64
#define ID_UZUNLUK 16

//threadin üretici mi tüketici mi olduğunu sayı yerine isimle tutuyoruz
typedef enum {
	THREAD_URETICI,
	THREAD_TUKETICI 
} ThreadTuru;

//tek bir tamponun harfi ve kapasitesi
typedef struct  
{
	char isim;
	int boyut;
} TamponAyar;

//tek bir threadin ayarları
typedef struct {
	char id[ID_UZUNLUK];
	ThreadTuru tur;
	//tükettiği tamponun tamponlar dizisindeki sırası yoksa -1
	int girdi;
	//ürettiği tamponun tamponlar dizisindeki sırası yoksa -1
	int cikti;
	//iki işlem arasındaki bekleme süresi ms cinsinden
	int aralik_ms;
} ThreadAyar;

//tüm yapılandırmayı tek yapıda topluyoruz main bunu diğer modüllere işaretçi olarak veriyor
typedef struct {
	TamponAyar tamponlar[MAKS_TAMPON];
	int tampon_sayisi;
	ThreadAyar threadler[MAKS_THREAD];
	int thread_sayisi;
	//t satırındaki çalışma süresi saniye cinsinden
	int sure_sn;
	int kilitlenme_modu; //mod kilitlenme satırı varsa 1 tüketiciler kilitleri tutarak çalışıyor  
}Config;

//dosyayı okuyup cfg yapısını dolduruyoruz başarılıysa 0 hata varsa -1 döndürüyoruz
int config_oku(const char *dosya_yolu, Config *cfg);
//okunan yapılandırmayı ekrana yazıyoruz
void config_yazdir(const Config *cfg);

#endif
