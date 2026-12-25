//thread->safe loglama kısmı
//birden fazla thread aynı anda log yazdığında satırların birbirlerine karışmaması için
//tüm yazma işlemlerini tek bir mutex ile koruyuz
//her satırın başına program başlangıcından bu yana geçen süresi ms olarak ekliyoruz

#ifndef LOGGER_H
#define LOGGER_H

//logger başlıyor
//dosya_yolu verilirse loglar hem erkana hem dosyaya yazılıyor, NULL verilirse sadece ekrana
//threadler oluşmadan önce bir kez çağırıyoruz
//başarılı 0 dosya açılmazsa -1 dönüş değerleri

int logger_baslat(const char *dosya_yolu);

//birden fazla thread aynı anda güvenle çağrılabilir
void log_yaz(const char *format, ...) __attribute__((format(printf, 1, 2)));

//log dosyasını kapatıyouz tüm threadler bittikten sonra çağırıyoruz
void logger_kapat(void);

#endif
