//logger.c
//log_yaz fonksiyonunu ve log dosyasını burada yönetiyoruz

#include <stdio.h>
#include <stdarg.h>
#include <pthread.h>
#include "logger.h"
#include "utils.h"

//log dosyasını ve onu koruyan mutex'i burada tutuyoruz
//static yaptık ki sadece bu dosyadan erişilebilsinler
//PTHREAD_MUTEX_INITIALIZER ile mutex'i program başlarken hazır hale getiriyoruz,
//ayrıca pthread_mutex_init çağırmamız gerekmiyor
static FILE *log_dosya = NULL;
static pthread_mutex_t log_kilit = PTHREAD_MUTEX_INITIALIZER;

//0 ise sıradan loglar sadece dosyaya yazılıyor, log_uyari ile yazılanlar her zaman ekrana da çıkıyor
static int ekrana = 1;

int logger_baslat(const char *dosya_yolu, int ekrana_yaz) {
    ekrana = ekrana_yaz;
    if (dosya_yolu == NULL) return 0;   //sadece ekrana yazacağız

    //"w" ile açıyoruz, dosya varsa içeriği siliniyor ve her çalıştırmada temiz log oluyor
    log_dosya = fopen(dosya_yolu, "w");
    if (log_dosya == NULL) {
        perror(dosya_yolu);
        return -1;
    }
    return 0;
}

//log_yaz ve log_uyari'nin ortak gövdesi
//ekrana_zorla 1 ise ekrana yazma ayarı kapalı olsa bile satırı ekrana da basıyoruz
static void yaz(int ekrana_zorla, const char *format, va_list argumanlar) {
    //kritik bölge: ekran ve dosya paylaşılan kaynaklar aynı anda tek thread yazabiliyor
    pthread_mutex_lock(&log_kilit);

    //zamanı kilidi aldıktan sonra ölçüyoruz
    //böylece satırlar dosyada hangi sırayla görünüyorsa zaman damgaları da o sırayla artıyor
    double zaman = simdi_ms();

    if (log_dosya != NULL) {
        //aynı argümanları iki kez (dosya ve ekran) kullanabileceğimiz için kopyasını alıyoruz
        //bir va_list bir kez okunduktan sonra tekrar kullanılamıyor
        va_list kopya;
        va_copy(kopya, argumanlar);
        fprintf(log_dosya, "[%10.3f ms] ", zaman);
        vfprintf(log_dosya, format, kopya);
        fputc('\n', log_dosya);
        va_end(kopya);
    }

    if (ekrana || ekrana_zorla) {
        printf("[%10.3f ms] ", zaman);
        vprintf(format, argumanlar);
        putchar('\n');
    }

    pthread_mutex_unlock(&log_kilit);
}

void log_yaz(const char *format, ...) {
    //değişken sayıda argümanı (...) va_list ile alıp ortak fonksiyona aktarıyoruz
    va_list argumanlar;
    va_start(argumanlar, format);
    yaz(0, format, argumanlar);
    va_end(argumanlar);
}

void log_uyari(const char *format, ...) {
    va_list argumanlar;
    va_start(argumanlar, format);
    yaz(1, format, argumanlar);
    va_end(argumanlar);
}

void logger_kapat(void) {
    pthread_mutex_lock(&log_kilit);
    if (log_dosya != NULL) {
        fclose(log_dosya);
        log_dosya = NULL;
    }
    pthread_mutex_unlock(&log_kilit);
}