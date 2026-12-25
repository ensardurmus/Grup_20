//thread->safe loglama kısmı
//birden fazla thread aynı anda log yazdığında satırların birbirlerine karışmaması için
//tüm yazma işlemlerini tek bir mutex ile koruyuz 
//her satırın başına program başlangıcından bu yana geçen süresi ms olarak ekliyoruz

#ifndef LOGGER_H
#define LOGGER_H

//logger başlıyor 
//dosya_yolu verilirse loglar bu dosyaya yazılıyor NULL verilirse dosyaya yazılmıyor
//ekrana_yaz 1 ise loglar ekrana da basılıyor 60 saniyelik deneylerde yüz binlerce satır oluştuğu için
//deneylerde 0 verip ayrıntılı logu sadece dosyaya yazıyoruz
//threadler oluşturulmadan önce bir kez çağırıyoruz
//başarılıysa 0 dosya açılamazsa -1 döndürüyoruz

int logger_baslat(const char *dosya_yolu, int ekrana_yaz);

 //birden fazla thread aynı anda güvenle çağrılabilir
 void log_yaz(const char *format, ...) __attribute__((format(printf,1,2)));


 //log_yaz ile aynı ama ekrana yazma kapalı olsa bile satırı ekrana da basıyoruz
//kilitlenme raporları gibi kullanıcının mutlaka görmesi gereken olaylar için kullanıyoruz
void log_uyari(const char *format, ...) __attribute__((format(printf, 1, 2)));
 //log dosyasını kapatıyouz tüm threadler bittikten sonra çağırıyoruz 
 void logger_kapat(void);

 #endif