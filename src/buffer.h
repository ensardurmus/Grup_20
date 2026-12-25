//thread'ler arasında paylaşılan sınırlı tampon (bounded buffer)
//tamponu dairesel dizi olarak tutuyoruz ve bir mutex ile iki koşul değişkeniyle koruyoruz
//kilit aynı anda tek threadin tampona dokunmasını saplıyor
//dolu_degil tampon doluyken üreticiler burada bekleyecek
//bos_degil tampon boşken tüketiciler burada bekleyecek

#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>

typedef struct {
	char isim;
	int no; //tampon numarası
	int *veri; //elemanları tuttuğumuz dizi
	int kapasite; //dizinin boyutu
	int sayi; //dizideki eleman sayısı
	int bas; //dizideki ilk elemanın indeksi
	int son; //dizideki son elemanın indeksi
	int kapali; //1ise program bitecek bekleyen threadler uyanacak

	pthread_mutex_t kilit;
	pthread_cond_t dolu_degil;
	pthread_cond_t bos_degil;
} Tampon;

//tamponu verilen kapasiyte ile başlatır
//başarılı 0 döndürür, başarısız -1 döndürür
int tampon_olustur(Tampon *t, int no, char isim, int kapasite);

//tamponu kapatır ve bekleyen threadleri uyandırır
void tampon_yok_et(Tampon *t);
//tno işlemi yapan threadin numarası

//tampona bir eleman ekliyoruz doluysa yer açılana kadar bekleyecek
//başarılıysa 0 program bittiyse ya da tampon kapandıysa -1 dönecek
int tampon_ekle(Tampon *t, int deger, int tno);
int tampon_cikar(Tampon *t, int *deger, int tno);

//kilitlenme modunda tüketici iki tamponun kilidini kendi sırasıyla alıp tutabilsin diye ayırdık
//_kilitli ile biten fonksiyonlar kilidin zaten alınmış olduğunu varsayıyor

//kilidi alıyoruz, izli_kilit_al'ın dönüş değerini aynen döndürüyoruz (KILIT_ALINDI / BITIS / KURBAN)
int  tampon_kilitle(Tampon *t, int tno);
void tampon_kilidi_birak(Tampon *t, int tno);

//tampon boşsa veri gelene kadar bekleyecek
//beklerken tampon kapandıysa -1 dönecek veri geldiyse 0 dönecek
int tampon_veri_bekle(Tampon *t, int tno);
int tampon_yer_bekle(Tampon *t, int tno);

int tampon_dolu_kilitli(const Tampon *t);
int tampon_cikar_kilitli(Tampon *t, int tno);
void tampon_ekle_kilitli(Tampon *t, int deger, int tno);

//aldığımız elemanı tamponıun başına koyuyoruz 
//FIFO bozulmuyor 
void tampon_geri_koy_kilitli(Tampon *t, int deger, int tno);

//tamponun dolu boş olup olmadığını kontrol edeceğiz
int tampon_dolu_mu(Tampon *t);
int tampon_bos_mu(Tampon *t);

//program biterken tamponu kapatıyoruz ve bekleyen threadleri uyandırıyoruz
void tampon_kapat(Tampon *t);

#endif