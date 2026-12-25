
//sınırlı tampon işlemlerini burada yazıyoruz
//tampona dokunan her işlem kilit mutex'i altında yapılıyor, böylece yarış durumu oluşmuyor

#include <stdlib.h>
#include "buffer.h"
#include "deadlock.h"
#include "common/logger.h"

int tampon_olustur(Tampon *t, int no, char isim, int kapasite) {
    t->veri = malloc(sizeof(int) * kapasite);
    if (t->veri == NULL) return -1;

    t->isim = isim;
    t->no = no;
    t->kapasite = kapasite;
    t->sayi = 0;
    t->bas = 0;
    t->son = 0;
    t->kapali = 0;

    pthread_mutex_init(&t->kilit, NULL);
    pthread_cond_init(&t->dolu_degil, NULL);
    pthread_cond_init(&t->bos_degil, NULL);
    return 0;
}

void tampon_yok_et(Tampon *t) {
    pthread_mutex_destroy(&t->kilit);
    pthread_cond_destroy(&t->dolu_degil);
    pthread_cond_destroy(&t->bos_degil);
    free(t->veri);
    t->veri = NULL;
}

//düşük seviye işlemler 

int tampon_kilitle(Tampon *t, int tno) {
    int sonuc = izli_kilit_al(&t->kilit, t->no, tno);
    if (sonuc == KILIT_ALINDI) {
        log_yaz("%s, %c kilidini aldı", thread_adi(tno), t->isim);
    }
    return sonuc;
}

void tampon_kilidi_birak(Tampon *t, int tno) {
    //bıraktı satırını unlock'tan önce yazıyoruz
    //sonra yazsaydık başka bir thread araya girip aldı yazabilir ve log sırası yanlış görünürdü
    log_yaz("%s, %c kilidini bıraktı", thread_adi(tno), t->isim);
    izli_kilit_birak(&t->kilit, t->no, tno);
}

int tampon_veri_bekle(Tampon *t, int tno) {
    //if değil while kullanıyoruz çünkü uyandığımızda tampon yine boş olabilir
    //başka bir tüketici bizden önce davranıp gelen elemanı almış olabilir
    //pthread_cond_wait nadiren sebepsiz uyanabiliyor (spurious wakeup)
    while (t->sayi == 0 && !t->kapali) {
        log_yaz("%s, %c boş, bekliyor (kilidi bıraktı)", thread_adi(tno), t->isim);
        //cond_wait kilidi bırakıp uyuyor, uyanınca kilidi tekrar alıp dönüyor
        izli_kosul_bekle(&t->bos_degil, &t->kilit, t->no, tno);
        log_yaz("%s uyandı, %c kilidini tekrar aldı", thread_adi(tno), t->isim);
    }
    return t->kapali ? -1 : 0;
}

int tampon_yer_bekle(Tampon *t, int tno) {
    while (t->sayi == t->kapasite && !t->kapali) {
        log_yaz("%s, %c dolu, bekliyor (kilidi bıraktı)", thread_adi(tno), t->isim);
        izli_kosul_bekle(&t->dolu_degil, &t->kilit, t->no, tno);
        log_yaz("%s uyandı, %c kilidini tekrar aldı", thread_adi(tno), t->isim);
    }
    return t->kapali ? -1 : 0;
}

int tampon_dolu_kilitli(const Tampon *t) {
    return t->sayi == t->kapasite;
}

int tampon_cikar_kilitli(Tampon *t, int tno) {
    //en eski elemanı alıyoruz (ilk giren ilk çıkar, FIFO)
    int deger = t->veri[t->bas];
    t->bas = (t->bas + 1) % t->kapasite;
    t->sayi--;
    log_yaz("%s, %c tamponundan %d aldı (doluluk %d/%d)",
            thread_adi(tno), t->isim, deger, t->sayi, t->kapasite);

    //tampon artık dolu değil, bekleyen bir üretici varsa uyandırıyoruz
    pthread_cond_signal(&t->dolu_degil);
    return deger;
}

void tampon_ekle_kilitli(Tampon *t, int deger, int tno) {
    //dairesel diziye ekliyoruz: son indeksi dizinin sonuna gelince % ile başa dönüyor
    t->veri[t->son] = deger;
    t->son = (t->son + 1) % t->kapasite;
    t->sayi++;
    log_yaz("%s, %c tamponuna %d ekledi (doluluk %d/%d)",
            thread_adi(tno), t->isim, deger, t->sayi, t->kapasite);

    //tampon artık boş değil, bekleyen bir tüketici varsa uyandırıyoruz
    pthread_cond_signal(&t->bos_degil);
}

void tampon_geri_koy_kilitli(Tampon *t, int deger, int tno) {
    //bas indeksini bir geri alıp elemanı oraya koyuyoruz
    //+ kapasite ekledik ki bas 0 iken -1 yerine dizinin son indeksine dönsün
    t->bas = (t->bas - 1 + t->kapasite) % t->kapasite;
    t->veri[t->bas] = deger;
    t->sayi++;
    log_yaz("%s, %d değerini %c tamponuna geri koydu (doluluk %d/%d)",
            thread_adi(tno), deger, t->isim, t->sayi, t->kapasite);
    pthread_cond_signal(&t->bos_degil);
}

//--- yüksek seviye işlemler ---
//düşük seviye fonksiyonları birleştiriyoruz: kilitle, bekle, işlemi yap, bırak

int tampon_ekle(Tampon *t, int deger, int tno) {
    if (tampon_kilitle(t, tno) != KILIT_ALINDI) return -1;

    if (tampon_yer_bekle(t, tno) != 0) {
        log_yaz("%s, %c tamponu kapandı", thread_adi(tno), t->isim);
        tampon_kilidi_birak(t, tno);
        return -1;
    }
    tampon_ekle_kilitli(t, deger, tno);
    tampon_kilidi_birak(t, tno);
    return 0;
}

int tampon_cikar(Tampon *t, int *deger, int tno) {
    if (tampon_kilitle(t, tno) != KILIT_ALINDI) return -1;

    if (tampon_veri_bekle(t, tno) != 0) {
        log_yaz("%s, %c tamponu kapandı", thread_adi(tno), t->isim);
        tampon_kilidi_birak(t, tno);
        return -1;
    }
    *deger = tampon_cikar_kilitli(t, tno);
    tampon_kilidi_birak(t, tno);
    return 0;
}

//--- diğer ---

int tampon_dolu_mu(Tampon *t) {
    //sayi değişkenini başka bir thread aynı anda değiştiriyor olabilir
    //tek satırlık okuma için bile kilit alıyoruz ki yarım kalmış bir değer okumayalım
    pthread_mutex_lock(&t->kilit);
    int dolu = (t->sayi == t->kapasite);
    pthread_mutex_unlock(&t->kilit);
    return dolu;
}

int tampon_bos_mu(Tampon *t) {
    pthread_mutex_lock(&t->kilit);
    int bos = (t->sayi == 0);
    pthread_mutex_unlock(&t->kilit);
    return bos;
}

void tampon_kapat(Tampon *t) {
    //main thread izlenen bir thread olmadığı için burada düz lock kullanıyoruz
    //bu noktada calisiyor bayrağı 0 olduğundan kilit tutan thread'ler kısa sürede bırakıyor
    pthread_mutex_lock(&t->kilit);
    t->kapali = 1;
    //signal sadece bir thread'i uyandırıyor, broadcast bekleyen herkesi uyandırıyor
    pthread_cond_broadcast(&t->dolu_degil);
    pthread_cond_broadcast(&t->bos_degil);
    pthread_mutex_unlock(&t->kilit);
    log_yaz("%c tamponu kapatıldı", t->isim);
}