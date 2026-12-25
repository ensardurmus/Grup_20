//main.c
//programın giriş noktası
//config'i okuyup tamponları, üretici/tüketici thread'lerini ve kilitlenme izleyicisini başlatıyoruz
//t saniye bekleyip tüm thread'leri durduruyor ve özet yazıyoruz

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <sys/resource.h>
#include <pthread.h>
#include <stdatomic.h>
#include "common/utils.h"
#include "common/logger.h"
#include "config.h"
#include "buffer.h"
#include "baglam.h"
#include "producer.h"
#include "consumer.h"
#include "deadlock.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Kullanım: %s <config_dosyası> [log_dosyası]\n", argv[0]);
        fprintf(stderr, "  log dosyası verilirse ayrıntılı log sadece dosyaya yazılır,\n");
        fprintf(stderr, "  ekranda yapılandırma, kilitlenme raporları ve özet görünür\n");
        return 1;
    }

    zaman_baslat();

    Config cfg;
    if (config_oku(argv[1], &cfg) != 0) {
        fprintf(stderr, "Yapılandırma okunamadı, program sonlandırılıyor.\n");
        return 1;
    }
    config_yazdir(&cfg);
    kaynak_grafi_analiz(&cfg);

    //log dosyası verilmediyse log.txt'ye yazıp ekrana da basıyoruz
    //verildiyse (deneylerde) ayrıntılı logu sadece dosyaya yazıyoruz, ekran yüz binlerce satırla dolmasın
    const char *log_yolu = (argc >= 3) ? argv[2] : "log.txt";
    int ekrana = (argc < 3);
    if (logger_baslat(log_yolu, ekrana) != 0) return 1;

    //1) tamponları oluşturuyoruz
    //config'teki tamponlar[i] ile buradaki tamponlar[i] aynı indeksi kullanıyor
    //böylece ThreadAyar içindeki girdi/cikti indeksleri doğrudan bu diziyi gösteriyor
    //tamponun numarası (i) kilitlenme tablosunda kaynak numarası oluyor
    Tampon tamponlar[MAKS_TAMPON];
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        if (tampon_olustur(&tamponlar[i], i, cfg.tamponlar[i].isim, cfg.tamponlar[i].boyut) != 0) {
            fprintf(stderr, "%c tamponu için bellek ayrılamadı\n", cfg.tamponlar[i].isim);
            return 1;
        }
    }

    //2) tüm thread'lerin okuduğu ortak çalışma bayrağı
    //main bu bayrağı yazıyor, thread'ler okuyor; aynı değişkene farklı thread'lerden
    //eşzamanlı erişim olduğu için atomic kullanıyoruz
    atomic_int calisiyor = 1;

    //3) kilitlenme izleme tablosunu hazırlayıp izleyici thread'i başlatıyoruz
    //tablo, thread'ler kilit almaya başlamadan önce hazır olmalı
    izleme_baslat(&cfg, &calisiyor);
    pthread_t izleyici;
    if (pthread_create(&izleyici, NULL, izleyici_calis, NULL) != 0) {
        fprintf(stderr, "İzleyici thread'i oluşturulamadı\n");
        return 1;
    }

    //4) her thread için bağlam yapısını doldurup thread'i başlatıyoruz
    //baglamlar dizisi main bitene kadar yaşadığı için thread'lere adresini vermek güvenli
    pthread_t threadler[MAKS_THREAD];
    ThreadBaglam baglamlar[MAKS_THREAD];

    log_yaz("%d tampon, %d thread ile %d saniyelik çalışma başlıyor (%s mod)",
            cfg.tampon_sayisi, cfg.thread_sayisi, cfg.sure_sn,
            cfg.kilitlenme_modu ? "kilitlenme" : "normal");

    for (int i = 0; i < cfg.thread_sayisi; i++) {
        const ThreadAyar *a = &cfg.threadler[i];
        ThreadBaglam *b = &baglamlar[i];

        b->no = i;
        b->ayar = a;
        b->girdi = (a->girdi >= 0) ? &tamponlar[a->girdi] : NULL;
        b->cikti = (a->cikti >= 0) ? &tamponlar[a->cikti] : NULL;
        b->kilitlenme_modu = cfg.kilitlenme_modu;
        b->calisiyor = &calisiyor;
        b->uretilen = 0;
        b->tuketilen = 0;
        b->geri_alma = 0;

        //türüne göre hangi fonksiyonun çalışacağını seçiyoruz
        void *(*fonksiyon)(void *) = (a->tur == THREAD_URETICI) ? uretici_calis : tuketici_calis;

        if (pthread_create(&threadler[i], NULL, fonksiyon, b) != 0) {
            fprintf(stderr, "%s thread'i oluşturulamadı\n", a->id);
            return 1;
        }
    }

    //5) main thread t saniye uyuyor, bu sırada diğer thread'ler çalışıyor
    double baslangic_ms = simdi_ms();
    uyku_ms((long)cfg.sure_sn * 1000);

    //6) durdurma: önce bayrağı indiriyoruz, sonra tamponları kapatıyoruz
    //bayrak, döngünün başındaki ve kilit bekleyen thread'lerin çıkmasını sağlıyor
    //kapatma ise tamponda veri/yer bekleyen thread'leri uyandırıp çıkarıyor
    log_yaz("süre doldu, thread'ler durduruluyor");
    atomic_store(&calisiyor, 0);
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_kapat(&tamponlar[i]);
    }

    //7) tüm thread'lerin bitmesini bekliyoruz
    //join'den sonra thread'in yazdığı sayaç değerlerini okumak güvenli,
    //çünkü join thread'in tüm yazmalarının main'e görünür olmasını garanti ediyor
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        pthread_join(threadler[i], NULL);
    }
    pthread_join(izleyici, NULL);

    //gerçek çalışma süresi: thread'lerin kapanması birkaç ms sürdüğü için t'den biraz uzun oluyor
    double sure_sn = (simdi_ms() - baslangic_ms) / 1000.0;

    //8) özet
    long toplam_uretilen = 0, toplam_tuketilen = 0, toplam_kalan = 0;
    double toplam_kilit = 0, toplam_veri = 0;
    long toplam_islem = 0;

    printf("\n===== Özet =====\n");
    printf("%-4s %9s %9s %9s %12s %12s %10s %9s\n", "id", "üretilen", "tüketilen", "geri alma",
           "kilit(ms)", "veri(ms)", "ort.(ms)", "bloke(%)");
    for (int i = 0; i < cfg.thread_sayisi; i++) {
        const ThreadBaglam *b = &baglamlar[i];
        double kilit = kilit_bekleme_ms(i);
        double veri = veri_bekleme_ms(i);

        //bir işlem başına ortalama bekleme süresi: toplam bekleme / yapılan işlem sayısı
        //üretici için işlem = üretim, tüketici için işlem = tüketim
        long islem = (b->ayar->tur == THREAD_URETICI) ? b->uretilen : b->tuketilen;
        double ortalama = (islem > 0) ? (kilit + veri) / islem : 0.0;

        //bloke oranı: thread'in çalışma süresinin yüzde kaçını beklerken geçirdiği
        double bloke = (kilit + veri) / (sure_sn * 1000.0) * 100.0;

        printf("%-4s %9ld %9ld %9ld %12.1f %12.1f %10.2f %8.1f%%\n", b->ayar->id,
               b->uretilen, b->tuketilen, b->geri_alma, kilit, veri, ortalama, bloke);

        toplam_uretilen += b->uretilen;
        toplam_tuketilen += b->tuketilen;
        toplam_kilit += kilit;
        toplam_veri += veri;
        toplam_islem += islem;
    }
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        printf("Tampon %c: sonda %d öğe kaldı, %ld kez kilit çekişmesi\n",
               tamponlar[i].isim, tamponlar[i].sayi, cekisme_sayisi(i));
        toplam_kalan += tamponlar[i].sayi;
    }

    //doğruluk kontrolü: hiçbir öğe kaybolmamalı ya da iki kez tüketilmemeli
    //kurban seçilen thread'ler öğeyi geri koyduğu için kilitlenme modunda da eşitlik korunmalı
    printf("Toplam: %ld üretildi, %ld tüketildi, %ld tamponda kaldı\n",
           toplam_uretilen, toplam_tuketilen, toplam_kalan);
    if (toplam_uretilen == toplam_tuketilen + toplam_kalan) {
        printf("Doğruluk kontrolü: BAŞARILI (üretilen = tüketilen + kalan)\n");
    } else {
        printf("Doğruluk kontrolü: HATALI, öğe kaybı ya da tekrarı var!\n");
    }

    //9) performans metrikleri
    //cpu kullanımı: getrusage tüm thread'lerin kullanıcı ve çekirdek modunda harcadığı işlemci süresini veriyor
    //bunu geçen gerçek süreye bölüyoruz; %100 bir çekirdeğin tamamen dolu olması demek
    struct rusage kullanim;
    getrusage(RUSAGE_SELF, &kullanim);
    double cpu_sn = kullanim.ru_utime.tv_sec + kullanim.ru_utime.tv_usec / 1e6
                  + kullanim.ru_stime.tv_sec + kullanim.ru_stime.tv_usec / 1e6;

    int kilitlenme = kilitlenme_sayisi();
    printf("\n===== Performans Metrikleri =====\n");
    printf("Çalışma süresi           : %.2f sn\n", sure_sn);
    printf("Verim (throughput)       : %.1f öğe/sn (tüketilen)\n", toplam_tuketilen / sure_sn);
    printf("Ortalama bekleme süresi  : %.2f ms/işlem (kilit %.2f + veri %.2f)\n",
           toplam_islem > 0 ? (toplam_kilit + toplam_veri) / toplam_islem : 0.0,
           toplam_islem > 0 ? toplam_kilit / toplam_islem : 0.0,
           toplam_islem > 0 ? toplam_veri / toplam_islem : 0.0);
    printf("Ortalama bloke oranı     : %.1f%% (thread başına)\n",
           (toplam_kilit + toplam_veri) / (sure_sn * 1000.0 * cfg.thread_sayisi) * 100.0);
    printf("CPU kullanımı            : %.1f%% (%.2f sn işlemci süresi)\n", cpu_sn / sure_sn * 100.0, cpu_sn);
    printf("Kilitlenme sayısı        : %d\n", kilitlenme);
    printf("Kilitlenme sıklığı       : %.1f / dakika\n", kilitlenme / (sure_sn / 60.0));

    //10) temizlik
    for (int i = 0; i < cfg.tampon_sayisi; i++) {
        tampon_yok_et(&tamponlar[i]);
    }
    logger_kapat();
    return 0;
}
