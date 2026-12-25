//her thread'in hangi kilidi tuttuğunu ve hangi kilidi beklediğini göstericez
//kilitlenmeyi kullanıcıya gösterip döngüdeki bir threadi kurban seçerek çözüyoruz

#ifndef DEADLOCK_H
#define DEADLOCK_H

#include <pthread.h>
#include <stdatomic.h>
#include "config.h"

//izli_kilit_al fonk dönüş değerleri
#define KILIT_ALINDI 0  //kilidi aldık
#define KILIT_BITIS -1 //beklerken program bitti kilidi almadan döndük
#define KILIT_KURBAN -2 

void izleme_baslat(const Config *cfg, atomic_int *calisiyor);

//thread numarasından thread adını veriyoruz, log mesajlarında kullanacağız
const char *thread_adi(int tno);

//kilidi alıp tabloya kaydediyoruz 
//kilit doluysa beklerken tabloya hangi kilidi beklediğimizi yazıyoruz ki izleyici görsün

int izli_kilit_al(pthread_mutex_t *kilit, int kaynak, int tno);

//kilidi bırakıyoruz ve tablodan siliyoruz 
void izli_kilit_birak(pthread_mutex_t *kilit, int kaynak, int tno);

//pthread_cond_waitin izlenen hali
void izli_kosul_bekle(pthread_cond_t *kosul, pthread_mutex_t *kilit, int kaaynak, int tno);

//izleyici threadin fonksiyonu 
void *izleyici_calis(void *arg);

//config'teki tampon bağımlılıklarından kaynak grafiğini kurup döngü arıyoruz (statik analiz)
//bir tüketici X'ten alıp Y'ye üretiyorsa X -> Y kenarı var; A -> B -> A gibi bir döngü,
//kilitlenme modunda kilitlerin zıt sırada isteneceğini önceden gösteriyor
//döngü varsa 1, yoksa 0 döndürüyoruz
int kaynak_grafi_analiz(const Config *cfg);


int kilitlenme_sayisi(void);//tespit edilen kilitlenme sayısı
long cekisme_sayisi(int kaynak);//kilidi dolu olup beklemek zorunda kalan istek sayısı
double kilit_bekleme_ms(int tno);//threadin kilit beklerken geçirdiği toplam süre
double veri_bekleme_ms(int tno);//threadin dolu boş tamponda beklerken geçirdiği toplam süre

#endif