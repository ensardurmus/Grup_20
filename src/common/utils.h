#ifndef UTILS_H
#define UTILS_H

//fonksiyon imzalarını buraya yazıyorum 
/* zaman ölçümü için başlangıç noktasını kaydedecek burada
mainin başında threadler oluşturulmadan çağırılmalıdır çünkü baslangic değişkeni paylaşılan bir değer threadler çalışırken değiştirilirse 
ölçüm bozulur.*/
void zaman_baslat(void);

/* zaman_baslat() çağrıldığı andan itibaren bu yna geçen süreyi verir 
dönüş de geçen süre ms cinsinden ondalıklıdır
birden fazla thred de aynı anda güvenle çağrılabilir simdi_ms paylaşılan değişkeni sadece okuyor hiç yazmıyo aynı anda okumak yarış durumu 
yaratmaz*/
double simdi_ms(void);

/*çağıran threadi verilen süre kadar uyutan fonksiyın parametre ms cinsinden
standart sleep saniye cinsinden aldığı için burada ms istenmiş bunu kullandık*/
void uyku_ms(long ms);




#endif