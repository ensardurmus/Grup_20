//tüketici threadin döngüsünü burada yazıyoruz 

#include <stddef.h>
#include "consumer.h"
#include "baglam.h"
#include "deadlock.h"
#include "common/utils.h"
#include "common/logger.h"

//normal mod bir öğe alıp işliyor, çıktı tamponu varsa ona ekliyoruz
//devam etmek için 0 döngüden çıkmak için -1 döndürüyoruz
static int normal_adim(ThreadBaglam *b) {
    const char *id = b->ayar->id;
    int deger;

    //tampon boşsa tampon_cikar içinde bekliyoruz
    if (tampon_cikar(b->girdi, &deger, b->no) != 0) return -1;
    log_yaz("%s %d tüketti", id, deger);
    b->tuketilen++;

    //hesaplamayı simüle etmek için bekliyoruz
    //bu sırada hiçbir tampon kilidini tutmuyoruz, diğer thread'ler tamponlara erişebiliyor
    uyku_ms(b->ayar->aralik_ms);

    //bu tüketici aynı zamanda üretiyorsa işlediğimiz öğeyi diğer tampona ekliyoruz
    //işlemeyi değeri 1 artırarak temsil ettik, böylece log'da öğenin yolunu izleyebiliyoruz
    if (b->cikti != NULL) {
        int yeni = deger + 1;
        log_yaz("%s %d işledi, %d üretti", id, deger, yeni);
        if (tampon_ekle(b->cikti, yeni, b->no) != 0) return -1;
        b->uretilen++;
    }
    return 0;
}

//kilitlenme modu: girdi kilidini bırakmadan işliyor ve çıktı kilidini istiyoruz
//kurban seçilirsek aldığımız öğeyi geri koyup kilidi bırakıyoruz, böylece hiçbir öğe kaybolmuyor
//devam etmek için 0, döngüden çıkmak için -1 döndürüyoruz
static int kilitlenme_adimi(ThreadBaglam *b) {
    const char *id = b->ayar->id;
    Tampon *girdi = b->girdi;
    Tampon *cikti = b->cikti;

    // girdi kilidini alıyoruz ve veri gelene kadar bekliyoruz
    //bu noktada başka kilit tutmadığımız için burada normal cond_wait ile beklemek güvenli
    if (tampon_kilitle(girdi, b->no) != KILIT_ALINDI) return -1;
    if (tampon_veri_bekle(girdi, b->no) != 0) {
        tampon_kilidi_birak(girdi, b->no);
        return -1;
    }
    int deger = tampon_cikar_kilitli(girdi, b->no);

    //girdi kilidini tutarak işliyoruz (hold): kilidi işlem boyunca tutmak kilitlenme ihtimalini artırıyor
    log_yaz("%s %d aldı, %c kilidini tutarak işliyor", id, deger, girdi->isim);
    uyku_ms(b->ayar->aralik_ms);

    // girdi kilidini hâlâ tutarken çıktı kilidini istiyoruz (wait)
    log_yaz("%s, %c kilidini tutarken %c kilidini istiyor", id, girdi->isim, cikti->isim);
    int sonuc = tampon_kilitle(cikti, b->no);

    if (sonuc != KILIT_ALINDI) {
        //kurban seçildik ya da program bitiyor işlemi geri alıyoruz
        //öğe hâlâ elimizde ve girdi kilidi bizde öğeyi aldığımız yere geri koyabiliyoruz
        if (sonuc == KILIT_KURBAN) {
            log_yaz("%s kurban seçildi, işlemi geri alıyor", id);
            b->geri_alma++;
        }
        tampon_geri_koy_kilitli(girdi, deger, b->no);
        tampon_kilidi_birak(girdi, b->no);
        if (sonuc == KILIT_BITIS) return -1;

        //aynı threadlerle hemen tekrar kilitlenmemek için biraz bekliyoruz (geri çekilme)
        uyku_ms(b->ayar->aralik_ms);
        return 0;
    }

    //her iki kilit de bizde
    if (cikti->kapali || tampon_dolu_kilitli(cikti)) {
        //çıktı tamponu kapandıysa ya da doluysa işlemi geri alıyoruz
        //dolu tamponda girdi kilidini tutarak bekleseydik, B'den tüketen thread'ler A kilidini beklerken
        //biz de B'de yer açılmasını bekliyor olurduk; bu bir kilit beklemesi olmadığı için bekleme
        //grafiğinde görünmez ve tespit edilemeyen bir kilitlenme oluşurdu
        //böylece kilitlenmeyi sadece kilitlerin zıt sırada alınmasıyla sınırlı tutuyoruz
        int kapandi = cikti->kapali;
        if (!kapandi) log_yaz("%s, %c dolu, işlemi geri alıp sonra tekrar deneyecek", id, cikti->isim);
        tampon_kilidi_birak(cikti, b->no);
        tampon_geri_koy_kilitli(girdi, deger, b->no);
        tampon_kilidi_birak(girdi, b->no);
        if (kapandi) return -1;
        uyku_ms(b->ayar->aralik_ms);
        return 0;
    }

    //öğeyi aktarıp kilitleri aldığımız sıranın tersiyle bırakıyoruz
    int yeni = deger + 1;
    tampon_ekle_kilitli(cikti, yeni, b->no);
    tampon_kilidi_birak(cikti, b->no);
    tampon_kilidi_birak(girdi, b->no);
    log_yaz("%s %d tüketti, işleyip %d üretti", id, deger, yeni);
    b->tuketilen++;
    b->uretilen++;
    return 0;
}

void *tuketici_calis(void *arg) {
    ThreadBaglam *b = (ThreadBaglam *)arg;
    const char *id = b->ayar->id;

    //kilitlenme modu sadece hem tüketip hem üreten (iki kilit kullanan) tüketicileri etkiliyor
    int kilitlenme = b->kilitlenme_modu && b->cikti != NULL;

    if (b->cikti != NULL) {
        log_yaz("%s başladı (tüketici, %c tamponundan alıp %c tamponuna üretiyor, %d ms, %s mod)",
                id, b->girdi->isim, b->cikti->isim, b->ayar->aralik_ms,
                kilitlenme ? "kilitlenme" : "normal");
    } else {
        log_yaz("%s başladı (tüketici, %c tamponundan, %d ms)",
                id, b->girdi->isim, b->ayar->aralik_ms);
    }

    while (atomic_load(b->calisiyor)) {
        int sonuc = kilitlenme ? kilitlenme_adimi(b) : normal_adim(b);
        if (sonuc != 0) break;
    }

    log_yaz("%s sonlandı (%ld öğe tüketti, %ld öğe üretti, %ld geri alma)",
            id, b->tuketilen, b->uretilen, b->geri_alma);
    return NULL;
}