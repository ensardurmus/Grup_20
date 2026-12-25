//config.c
//yapılandırma dosyasını satır satır okuyup Config yapısını dolduruyoruz
//dosyada tampon tanımı süre mod bağlantı ve zamanlama satırları bulunabiliyor
//satırdaki iki eğik çizgiden sonrasını yorum sayıp atlıyoruz

//strtok_r posix fonksiyonu olduğu için bu tanımı ekledik
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "config.h"

//satırın başındaki ve sonundaki boşlukları temizliyoruz
//baştakileri silmek yerine işaretçiyi ileri kaydırıp yeni başlangıcı döndürüyoruz
static char *bosluk_temizle(char *s)
{
	//unsigned char çevirisi türkçe karakterlerin negatif değer olarak gelmesini engelliyor
	while(isspace((unsigned char)*s)) s++;

	//metin tamamen boşsa burada çıkıyoruz
	if(*s == '\0') return s;

	char *son = s + strlen(s) - 1;

	//sondan geriye yürüyüp boşlukların yerine metin sonu karakteri yazıyoruz
	while(son > s && isspace((unsigned char)*son))
	{
		*son = '\0';
		son--;
	}
	return s;
}

//tampon adını tamponlar dizisindeki sırasına çeviriyoruz bulamazsak -1 döndürüyoruz
//tampon adları tek harf olduğu için uzunluğu bir olmayan metin tampon olamaz
static int tampon_indeks(const Config *cfg, const char *ad)
{
	if(strlen(ad) != 1) return -1;

	for (int i= 0; i<cfg->tampon_sayisi;i++)
	{
		if(cfg->tamponlar[i].isim == ad[0]) return i;
	}
	return -1;
}

//id ile verilen threadi arıyoruz varsa onu yoksa yenisini ekleyip döndürüyoruz
//P1 dosyada hem bağlantıda hem zamanlamada geçtiği için ikinci seferde var olanı buluyoruz
static ThreadAyar *thread_bul_veya_ekle(Config *cfg, const char *id)
{
	for(int i=0; i<cfg->thread_sayisi;i++)
	{
		if(strcmp(cfg->threadler[i].id, id) == 0) return &cfg->threadler[i];
	}

	//eklemeden önce dizide yer olduğunu ve idnin P ya da C ile başladığını kontrol ediyoruz
	if(cfg->thread_sayisi >= MAKS_THREAD) return NULL;
	if((id[0] != 'P' && id[0] != 'C') || strlen(id) < 2 || strlen(id) >= ID_UZUNLUK)
	{return NULL;}

	ThreadAyar *t = &cfg->threadler[cfg->thread_sayisi];
	cfg->thread_sayisi++;
	
	//uzunluğu yukarıda kontrol ettiğimiz için strcpy taşma yapmıyor
	strcpy(t->id,id);
	//türü idnin ilk harfine göre belirliyoruz bağlantı ve zamanlama bilgisi sonraki satırlarda gelecek
	t->tur = (id[0] == 'P') ? THREAD_URETICI : THREAD_TUKETICI;
	t->girdi = -1;
	t->cikti = -1;
	t->aralik_ms = 0;
	return t;
}

//A[22] biçimindeki tampon satırını işliyoruz
static int tampon_satiri(Config *cfg, const char *satir, int satir_no)
{
	char isim;
	int boyut;

	//diziyi taşırmamak için önce yer var mı bakıyoruz
	if(cfg->tampon_sayisi >= MAKS_TAMPON)
	{
		fprintf(stderr, "Satır %d: en fazla %d tampon tanımlanabilir\n.", satir_no, MAKS_TAMPON);
		return -1;
	}

	//sscanf ile harfi ve boyutu okuyoruz iki değer okunamazsa satır bozuk demektir
	//harfin büyük harf ve boyutun pozitif olmasını da şart koşuyoruz
	if(sscanf(satir, "%c[%d]", &isim, &boyut) !=2 || !isupper((unsigned char)isim) || boyut <= 0)
	{
		fprintf(stderr, "Satır %d: geçersiz tampon tanımı: %s\n", satir_no, satir);
		return -1;
	}

	//tamponu dizinin sonuna ekliyoruz
	cfg->tamponlar[cfg->tampon_sayisi].isim = isim;
	cfg->tamponlar[cfg->tampon_sayisi].boyut = boyut;
	cfg->tampon_sayisi++;
	return 0;

}

//P1>A A>C1 ve B>C3>A biçimindeki bağlantı satırlarını işliyoruz
//strtok_r metni değiştirdiği için parametre const değil
static int baglanti_satiri(Config *cfg, char *satir, int satir_no)
{
	char *parca[3];
	int n = 0;
	char *kalan;

	//satırı büyüktür işaretlerinden parçalara bölüyoruz
	//strtok yerine strtok_r kullandık çünkü strtok kaldığı yeri ortak bir değişkende tutuyor ve thread güvenli değil
	char *p = strtok_r(satir,">",&kalan);
	while(p!=NULL)
	{
		if(n==3)
		{
			fprintf(stderr, "Satır %d: bağlantıda en fazla 3 parca olabilir\n", satir_no);
			return -1;
		}
		parca[n] = bosluk_temizle(p);
		n++;
		p = strtok_r(NULL, ">",&kalan);
	}

	ThreadAyar *t = NULL;
	int giris=-1,cikis=-1;

	//iki parça varsa ve ikinci parça tampon ise thread bu tampona üretiyor P1>A gibi
	if(n==2 && tampon_indeks(cfg, parca[1]) !=-1)
	{
		t = thread_bul_veya_ekle(cfg,parca[0]);
		cikis=tampon_indeks(cfg,parca[1]);
	}else if(n==2 && tampon_indeks(cfg, parca[0]) !=-1)
	{
		//birinci parça tampon ise thread bu tampondan tüketiyor A>C1 gibi
		t = thread_bul_veya_ekle(cfg, parca[1]);
		giris = tampon_indeks(cfg,parca[0]);
	}
	else if(n==3){
		//üç parça varsa ortadaki thread ilk tampondan alıp son tampona üretiyor B>C3>A gibi
		//bunu sadece tüketiciler yapabildiği için ortadaki thread C olmalı
		giris = tampon_indeks(cfg,parca[0]);
		t=thread_bul_veya_ekle(cfg,parca[1]);
		cikis = tampon_indeks(cfg,parca[2]);
		if(giris == -1 || cikis == -1 || (t && t->tur != THREAD_TUKETICI)) t = NULL;

	}

	//yukarıda bir sorun olduysa t boş kalıyor ve tek bir hata mesajı yazıyoruz
	if(t == NULL)
	{
		fprintf(stderr, "Satır %d: geçersiz bağlantı (tanımsız tampon ya da hatalı thread adı) \n", satir_no );
		return -1;
	}

	//sadece bulunan değerleri yazıyoruz ki önceki satırlardan gelen bilgi silinmesin
	if(giris != -1) t-> girdi = giris;
	if(cikis != -1) t-> cikti = cikis;
	return 0;
}

//P1:2 biçimindeki zamanlama satırını işliyoruz
static int zamanlama_satiri(Config *cfg, const char *satir, int satir_no)
{
	char id[ID_UZUNLUK];
	int aralik;

	//iki noktaya kadar en fazla 15 karakter okuyoruz ki id dizisi taşmasın sonra sayıyı alıyoruz
	if(sscanf(satir, "%15[^:]:%d", id, &aralik) != 2 || aralik <= 0) {
		fprintf(stderr, "Satir %d: gecersiz zamanlama: %s\n",satir_no, satir);
		return -1;
	}
	ThreadAyar *t = thread_bul_veya_ekle(cfg, bosluk_temizle(id));
	if(t == NULL)
	{
		fprintf(stderr, "Satir %d: gecersiz thread adi: %s\n", satir_no,id);
		return -1;
	}

	t->aralik_ms = aralik;
	return 0;
}

//satırlar tek tek doğru olsa bile bütün eksik olabilir burada onu kontrol ediyoruz
//ilk hatada durmuyoruz kullanıcı tüm hataları bir kerede görsün diye hepsini yazıyoruz
static int dogrula(const Config *cfg)
{
	int hata = 0;
	if(cfg->tampon_sayisi == 0)
	{
		fprintf(stderr, "Hata: hic tampon tanimlanmamis\n");
		hata = 1;
	}
	if(cfg->sure_sn <= 0)
	{
		fprintf(stderr, "Hata: calisma suresi tanimlanmamis yad a gecersiz\n");
		hata = 1;
	}
	//ödev en az 3 thread olmasını şart koşuyor
	if(cfg->thread_sayisi < 3)
	{
		fprintf(stderr, "Hata: en az 3 thread gerekli su an elde olan thread sayisi : %d\n", cfg->thread_sayisi);
		hata = 1;
	}

	//her threadin zamanlaması ve bağlantısı verilmiş mi bakıyoruz
	for(int i=0; i<cfg->thread_sayisi; i++){
		const ThreadAyar *t = &cfg->threadler[i];
		if(t->aralik_ms <= 0)
		{
			fprintf(stderr, "Hata: %s icin zamanlama verilmemis\n", t->id);
			hata = 1;
		}
		if(t->tur == THREAD_URETICI && t->cikti == -1)
		{
			fprintf(stderr, "Hata: %s hicbir zaman tampona gitmiyor\n", t->id);
			hata = 1;
		}
		if(t->tur == THREAD_TUKETICI && t->girdi == -1)
		{
			fprintf(stderr, "Hata: tuketici %s hicbir zaman tampondan tuketmiyor\n", t->id);
			hata = 1;
		}
	}
	return hata ? -1 : 0;
}

//dosyayı açıp her satırı türüne göre ilgili fonksiyona gönderiyoruz
//başarılıysa 0 hata varsa -1 döndürüyoruz
int config_oku(const char *dosya_yolu, Config *cfg) {
	FILE *f = fopen(dosya_yolu, "r");
	if(f ==NULL) {
		//perror işletim sisteminin hata mesajını da ekliyor
		perror(dosya_yolu);
		return -1;
	}

	//yapıdaki tüm alanları sıfırlıyoruz ki sayaçlar sıfırdan başlasın
	memset(cfg, 0, sizeof(*cfg));

	char ham[256];
	int satir_no = 0;
	int hata = 0;

	//fgets dosyayı satır satır okuyor dosya bitince NULL döndürüyor
	while (fgets(ham, sizeof(ham), f) != NULL) {
		satir_no++;

		//iki eğik çizgi bulursak oraya metin sonu yazıp satırın geri kalanını yok sayıyoruz
		char *yorum = strstr(ham, "//");
		if(yorum != NULL) *yorum = '\0';

		//boş ya da sadece yorumdan oluşan satırları atlıyoruz
		char *satir = bosluk_temizle(ham);
		if(*satir == '\0') continue;

		//satır türünü belirlerken sıra önemli t ve mod satırlarını genel iki nokta kontrolünden önce yakalıyoruz
		int sonuc;
		if(strchr(satir, '[') != NULL) {
			sonuc = tampon_satiri(cfg,satir,satir_no);
		}else if(strncmp(satir, "t:", 2) == 0){
			if(sscanf(satir,"t:%d", &cfg->sure_sn) != 1 || cfg->sure_sn <= 0) {
				fprintf(stderr, "Satir %d: gecersiz sure : %s\n", satir_no, satir);
				sonuc = -1;
			}else{
				sonuc = 0;
			}
			
		}else if(strncmp(satir, "mod:", 4) == 0){
			//mod satırını genel iki nokta kontrolünden önce yakalıyoruz yoksa zamanlama satırı sanılırdı
			if(strcmp(satir + 4, "kilitlenme") == 0) {
				cfg->kilitlenme_modu = 1;
				sonuc = 0;
			} else if(strcmp(satir + 4, "normal") == 0) {
				cfg->kilitlenme_modu = 0;
				sonuc = 0;
			} else {
				fprintf(stderr, "Satır %d: geçersiz mod (normal ya da kilitlenme olmalı): %s\n", satir_no, satir);
				sonuc = -1;
			}
			
		}else if(strchr(satir, '>') != NULL)
			{
				sonuc = baglanti_satiri(cfg, satir,satir_no);
		}else if(strchr(satir, ':') != NULL){
			sonuc = zamanlama_satiri(cfg,satir,satir_no);
		}else {
			sonuc = fprintf(stderr, "Satir %d: taninmayan satir: %s\n",satir_no,satir);
			sonuc = -1;
		}

		//hata olsa da okumaya devam ediyoruz ki dosyadaki tüm hatalar görünsün
		if(sonuc != 0) hata = 1;

	}
	fclose(f);
	//satırlarda hata yoksa bütünü doğruluyoruz
	if(!hata && dogrula(cfg) != 0) hata = 1;
	return hata ? -1 : 0;
}

//okunan yapılandırmayı ekrana yazıyoruz
//tampon sıralarını tekrar harfe çeviriyoruz tampon yoksa tire yazıyoruz
void config_yazdir(const Config *cfg)
{
	printf("--------------YAPILANDIRMA--------------\n");
	printf("Calisma suresi : %d sn\n", cfg->sure_sn);

	for(int i=0; i< cfg->tampon_sayisi; i++){
		printf("Tampon %c: boyut %d\n", cfg->tamponlar[i].isim, cfg->tamponlar[i].boyut);

	}

	for(int i=0;i<cfg->thread_sayisi;i++){
		const ThreadAyar *t = &cfg->threadler[i];
		char girdi = (t->girdi >= 0) ? cfg->tamponlar[t->girdi].isim : '-';
		char cikti = (t->cikti >= 0) ? cfg->tamponlar[t->cikti].isim : '-';
		printf("%-4s %-9s girdi = %c cikti = %c aralik = %d ms\n",
		t->id,
		(t->tur == THREAD_URETICI) ? "URETICI" : "TUKETICI",
		girdi,cikti,t->aralik_ms);
			printf("Mod: %s\n", cfg->kilitlenme_modu ? "kilitlenme" : "normal");
	}
	printf("----------------------\n");
}
