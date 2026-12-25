#include <stdio.h>
#include <stdarg.h>
#include <pthread.h>
#include "logger.h"
#include "utils.h"

//log dosyasını ve onu koruyan mutexi burada tutuyoruz
//static yaptık ki sadece bu dosyadan erişilebilsibler
static FILE *log_dosya = NULL;
static pthread_mutex_t log_kilit = PTHREAD_MUTEX_INITIALIZER;

int logger_baslat(const char *dosya_yolu) {
	if(dosya_yolu == NULL) return 0; //sadece ekrana yazıcaz

	//w ile açıyopruz dosya varsa içeriği siliniyor ve her çalıştırmada temiz log oluyor
	log_dosya = fopen(dosya_yolu, "w");
	if(log_dosya == NULL) {
		perror(dosya_yolu);
		return -1;
	}
	return 0;
}

void log_yaz(const char *format, ...)
{
	//kritik bölge ekran ve dosya paylaşılan kaynaklar aynı anda tek thread yazabiliyor
	pthread_mutex_lock(&log_kilit);

	//zamanı kilidi aldıktan sonra açıyoruz
	//satırlar dosyada hangi sırayla görünüyorsa zaman damgaları da o sırayla artacak
	double zaman = simdi_ms();

	//değişken sayıda parametreyi ve va_list ile alıyruz
	va_list argumanlar;
	va_start(argumanlar, format);

	if(log_dosya != NULL) {
		//aynı argümanları iki kez kullancağımız için kopyasını alıcaz
		//bir va_list bir kez okunduktan sonra tekrar kullanılamıyor
		va_list kopya;
		va_copy(kopya, argumanlar);
		fprintf(log_dosya, "[%10.3f ms] ", zaman);
		vfprintf(log_dosya, format, kopya);
		fputc('\n', log_dosya);
		va_end(kopya);
	}

	printf("[%10.3f ms] ", zaman);
	vprintf(format, argumanlar);
	putchar('\n');

	va_end(argumanlar);
	pthread_mutex_unlock(&log_kilit);
}

void logger_kapat(void) {
	pthread_mutex_lock(&log_kilit);
	if(log_dosya != NULL) {
		fclose(log_dosya);
		log_dosya = NULL;
	}
	pthread_mutex_unlock(&log_kilit);
}
