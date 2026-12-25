#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "deadlock.h"
#include "common/logger.h"
#include "common/utils.h"

#define DENEME_DILIMI_MS 20 //kilit beklerken bu aralıkla uyanıp bayrakları kontrol edecek
#define IZLEME_ARALIGI_MS 100  //izleyici bu aralıkla bekleme grafiğini kontrol ediyor

//threadin o anki durumu
typedef enum {
	DURUM_CALISIYOR,
	DURUM_KILIT_BEKLIYOR,
	DURUM_VERI_BEKLIYOR
}ThreadDurum;

//takip tablosu 
static pthread_mutex_t tablo_kilit = PTHREAD_MUTEX_INITIALIZER;

static int thread_sayisi;
static int kaynak_sayisi;
static char thread_adlari[MAKS_THREAD][ID_UZUNLUK];
static char kaynak_adlari[MAKS_TAMPON];

static int sahip[MAKS_TAMPON];
static int bekledigi[MAKS_THREAD];
static ThreadDurum durum[MAKS_THREAD];

//izleyici bu bayrağı 1 yapınca kilit beklemeyi bırakıp KILIT_KURBAN ile döner
static atomic_int kurban[MAKS_THREAD];
static atomic_int *calisiyor_p;

static int kilitlenme_say;
static int kurban_sayac[MAKS_THREAD];
static long cekisme[MAKS_TAMPON];
static double kilit_bekleme[MAKS_THREAD];
static double veri_bekleme[MAKS_THREAD];

void izleme_baslat(const Config *cfg, atomic_int *calisiyor) {
    thread_sayisi = cfg->thread_sayisi;
    kaynak_sayisi = cfg->tampon_sayisi;
    calisiyor_p = calisiyor;

    for (int i = 0; i < thread_sayisi; i++) {
        strcpy(thread_adlari[i], cfg->threadler[i].id);
        bekledigi[i] = -1;
        durum[i] = DURUM_CALISIYOR;
        atomic_store(&kurban[i], 0);
    }
    for (int r = 0; r < kaynak_sayisi; r++) {
        kaynak_adlari[r] = cfg->tamponlar[r].isim;
        sahip[r] = -1;
    }
}

const char *thread_adi(int tno) {
    return thread_adlari[tno];
}

//şimdiki saate ms ekleyip timespec olarak döndürür
static struct timespec simdiden_sonra(long ms) {
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_nsec += (ms % 1000) * 1000000L;
	ts.tv_sec += ms / 1000 + ts.tv_nsec / 1000000000L; 
	ts.tv_nsec %= 1000000000L;
	return ts;
}

int izli_kilit_al(pthread_mutex_t *kilit, int kaynak, int tno) {
	//önce beklemeden deneyeceğiz kilit boşsa hemen alıp çıkacak
	if(pthread_mutex_trylock(kilit) == 0) {
		pthread_mutex_lock(&tablo_kilit);
		sahip[kaynak] = tno;
		pthread_mutex_unlock(&tablo_kilit);
		return KILIT_ALINDI;
	}

	//kilit başka threadde kaynak çekişmesi var 
	//tabloya beklediğimiz kaynağı yazıyoruz ki izleyici bekleme grafiğinde görsün
	double baslangic = simdi_ms();
	pthread_mutex_lock(&tablo_kilit);
	bekledigi[tno] = kaynak;
	durum[tno] = DURUM_KILIT_BEKLIYOR;
	cekisme[kaynak]++;
	pthread_mutex_unlock(&tablo_kilit);

	//düz pthread_mutex_lock() yerine zaman aşımı ile bekleme yapıyoruz ki izleyici kilitlenme tespit edebilsin
	int sonuc;
	for(;;) {
		if(atomic_load(&kurban[tno])) {sonuc = KILIT_KURBAN; break;} //izleyici bu threadi kurban seçti
		if(!atomic_load(calisiyor_p)) {sonuc = KILIT_BITIS; break;} 

		struct timespec son = simdiden_sonra(DENEME_DILIMI_MS);
		if(pthread_mutex_timedlock(kilit, &son) == 0) { sonuc = KILIT_ALINDI; break;} //kilit alındı
		//ETIMEDOUT ise zaman aşımı oldu, tekrar deneyecek
	}


	pthread_mutex_lock(&tablo_kilit);
	bekledigi[tno] = -1;
	durum[tno] = DURUM_CALISIYOR;
	if(sonuc == KILIT_ALINDI) sahip[kaynak] = tno;
	kilit_bekleme[tno] += simdi_ms() - baslangic;
	pthread_mutex_unlock(&tablo_kilit);

	//kurban bayrağını her durumda indiriyoruz ki izleyici tekrar kurban seçmesin
	atomic_store(&kurban[tno], 0);
	return sonuc;
}

void izli_kilit_birak(pthread_mutex_t *kilit, int kaynak, int tno) {
	(void) tno; //şimdilik kullanılmıyor
	pthread_mutex_lock(&tablo_kilit);
	sahip[kaynak] = -1;
	pthread_mutex_unlock(&tablo_kilit);
	pthread_mutex_unlock(kilit);
}

void izli_kosul_bekle(pthread_cond_t *kosul, pthread_mutex_t *kilit,int kaynak, int tno) {
	pthread_mutex_lock(&tablo_kilit);
	sahip[kaynak] = -1;
	durum[tno] = DURUM_VERI_BEKLIYOR;
	pthread_mutex_unlock(&tablo_kilit);

	double baslangic = simdi_ms();
	pthread_cond_wait(kosul, kilit);

	//uyandı ve kilidi tekrar aldı 
	pthread_mutex_lock(&tablo_kilit);
	sahip[kaynak] = tno;
	durum[tno] = DURUM_CALISIYOR;
	veri_bekleme[tno] += simdi_ms() - baslangic;
	pthread_mutex_unlock(&tablo_kilit);
}

//izleyici 
//tablonun anlık kopyası 
typedef struct {
	int sahip[MAKS_TAMPON];
	int bekledigi[MAKS_THREAD];
	ThreadDurum durum[MAKS_THREAD];
} Anlik;

//tespit edilen kilitlenmeyi ayrıntılı olarak ekrana ve log'a yazıyoruz
//log_uyari kullanıyoruz ki ayrıntılı log ekrana kapalıyken bile kullanıcı kilitlenmeyi görsün
//ödevin istediği üç bilgiyi gösteriyoruz: döngüsel bekleme, bloke olmuş thread'ler ve kaynak çekişmesi
static void kilitlenmeyi_raporla(const Anlik *a, const int *dongu, int uzunluk, int kurban_tno) {
    log_uyari("!!! KİLİTLENME TESPİT EDİLDİ (#%d) !!!", kilitlenme_say);

    //1) döngüsel bekleme: döngüdeki her thread bir sonrakinin tuttuğu kilidi bekliyor
    for (int k = 0; k < uzunluk; k++) {
        int t = dongu[k];
        int sonraki = dongu[(k + 1) % uzunluk];   //son elemandan sonra başa dönüyoruz

        //thread'in tuttuğu kaynakları "A B " gibi bir metne topluyoruz
        char tuttuklari[MAKS_TAMPON * 2 + 1] = "";
        int n = 0;
        for (int r = 0; r < kaynak_sayisi; r++) {
            if (a->sahip[r] == t) {
                tuttuklari[n++] = kaynak_adlari[r];
                tuttuklari[n++] = ' ';
            }
        }
        tuttuklari[n] = '\0';

        log_uyari("    %s: %skilidini tutuyor, %c kilidini bekliyor (sahibi %s)",
                  thread_adlari[t], tuttuklari, kaynak_adlari[a->bekledigi[t]], thread_adlari[sonraki]);
    }

    //döngüyü tek satırda gösteriyoruz: C1 -> C3 -> C1
    char yol[512] = "";
    for (int k = 0; k < uzunluk; k++) {
        strcat(yol, thread_adlari[dongu[k]]);
        strcat(yol, " -> ");
    }
    strcat(yol, thread_adlari[dongu[0]]);
    log_uyari("    döngüsel bekleme: %s", yol);

    //2) bloke olmuş tüm thread'ler (döngüde olmayan ama kilitlenme yüzünden bekleyenler de dahil)
    for (int t = 0; t < thread_sayisi; t++) {
        if (a->durum[t] == DURUM_KILIT_BEKLIYOR) {
            int r = a->bekledigi[t];
            //kilidin sahibi yoksa sahip -1 oluyor, thread_adlari[-1] dizinin dışına çıkacağı için "-" yazıyoruz
            log_uyari("    bloke: %s, %c kilidini bekliyor (sahibi %s)", thread_adlari[t], kaynak_adlari[r],
                      a->sahip[r] >= 0 ? thread_adlari[a->sahip[r]] : "-");
        } else if (a->durum[t] == DURUM_VERI_BEKLIYOR) {
            log_uyari("    bloke: %s, tamponda veri veya yer bekliyor", thread_adlari[t]);
        }
    }

    //3) kaynak çekişmesi: her kilit için onu bekleyen thread sayısı
    for (int r = 0; r < kaynak_sayisi; r++) {
        int bekleyen = 0;
        for (int t = 0; t < thread_sayisi; t++) {
            if (a->durum[t] == DURUM_KILIT_BEKLIYOR && a->bekledigi[t] == r) bekleyen++;
        }
        if (bekleyen > 0) {
            log_uyari("    çekişme: %c kilidi (sahibi %s), %d thread bekliyor", kaynak_adlari[r],
                      a->sahip[r] >= 0 ? thread_adlari[a->sahip[r]] : "-", bekleyen);
        }
    }

    log_uyari("    çözüm: %s kurban seçildi, tuttuğu kilitleri bırakıp işlemini geri alacak",
              thread_adlari[kurban_tno]);
}

void *izleyici_calis(void *arg) {
    (void)arg;
    log_yaz("izleyici başladı (her %d ms'de bekleme grafiği kontrol ediliyor)", IZLEME_ARALIGI_MS);

    while (atomic_load(calisiyor_p)) {
        uyku_ms(IZLEME_ARALIGI_MS);

        //1) tablonun anlık kopyasını alıyoruz
        Anlik a;
        pthread_mutex_lock(&tablo_kilit);
        memcpy(a.sahip, sahip, sizeof(sahip));
        memcpy(a.bekledigi, bekledigi, sizeof(bekledigi));
        memcpy(a.durum, durum, sizeof(durum));
        pthread_mutex_unlock(&tablo_kilit);

        //bekleme grafiğini kuruyoruz
        //düğümler thread'ler; T thread'i R kilidini bekliyorsa ve R'yi S tutuyorsa T -> S kenarı var
        //bir thread aynı anda tek kilit beklediği için her düğümden en fazla bir kenar çıkıyor
        //sadece mutex bekleyenler kenar oluşturuyor; tamponda veri bekleyen thread hiçbir kilit tutmadığı
        //için döngünün parçası olamıyor
        int kenar[MAKS_THREAD];
        for (int t = 0; t < thread_sayisi; t++) {
            kenar[t] = -1;
            if (a.durum[t] == DURUM_KILIT_BEKLIYOR && a.bekledigi[t] >= 0) {
                kenar[t] = a.sahip[a.bekledigi[t]];
            }
        }

        //DFS ile döngü arıyoruz
        //beyaz: henüz ziyaret edilmedi, gri: şu anki yolun üzerinde, siyah: bitti
        //yol üzerinde ilerlerken gri bir düğüme tekrar gelirsek döngü bulduk demektir
        enum { BEYAZ, GRI, SIYAH };
        int renk[MAKS_THREAD] = {0};

        for (int bas = 0; bas < thread_sayisi; bas++) {
            if (renk[bas] != BEYAZ) continue;

            int yol[MAKS_THREAD];
            int uzunluk = 0;
            int u = bas;

            //kenarları takip edip yolu genişletiyoruz
            while (u != -1 && renk[u] == BEYAZ) {
                renk[u] = GRI;
                yol[uzunluk++] = u;
                u = kenar[u];
            }

            //gri bir düğüme vardıysak döngü var: döngü yol içinde o düğümden başlıyor
            if (u != -1 && renk[u] == GRI) {
                int k = 0;
                while (yol[k] != u) k++;
                int *dongu = &yol[k];
                int dongu_uzunluk = uzunluk - k;

                //döngüdeki bir thread zaten kurban seçildiyse ve henüz tepki vermediyse tekrar saymıyoruz
                int zaten_cozuluyor = 0;
                for (int j = 0; j < dongu_uzunluk; j++) {
                    if (atomic_load(&kurban[dongu[j]])) zaten_cozuluyor = 1;
                }

                if (!zaten_cozuluyor) {
                    //kurban olarak döngüde şimdiye kadar en az kurban seçilmiş thread'i seçiyoruz
                    //hep aynı thread'i seçseydik diğer thread kilidi hiç bırakmaz, kurban ise hiç ilerleyemezdi
                    //(açlık / starvation); eşitlik olursa numarası büyük olanı seçiyoruz
                    int kurban_tno = dongu[0];
                    for (int j = 1; j < dongu_uzunluk; j++) {
                        int t = dongu[j];
                        if (kurban_sayac[t] < kurban_sayac[kurban_tno] ||
                            (kurban_sayac[t] == kurban_sayac[kurban_tno] && t > kurban_tno)) {
                            kurban_tno = t;
                        }
                    }
                    kurban_sayac[kurban_tno]++;
                    kilitlenme_say++;
                    kilitlenmeyi_raporla(&a, dongu, dongu_uzunluk, kurban_tno);
                    atomic_store(&kurban[kurban_tno], 1);
                }
            }

            //bu yoldaki tüm düğümler incelendi
            for (int j = 0; j < uzunluk; j++) renk[yol[j]] = SIYAH;
        }
    }

    log_uyari("izleyici sonlandı (%d kilitlenme tespit edildi)", kilitlenme_say);
    return NULL;
}


//--- kaynak bağımlılık grafiği (statik analiz) ---

//tampon grafiğinde DFS: X tamponundan tüketip Y tamponuna üreten bir tüketici varsa X -> Y kenarı var
//yol dizisinde şu an üzerinde olduğumuz tamponları tutuyoruz, gri bir düğüme gelirsek döngü bulduk
//bu analiz izleme_baslat'tan önce çalışabildiği için tampon sayısını ve adlarını tablodan değil config'ten alıyoruz
static int tampon_dfs(const Config *cfg, int u, int kenar[MAKS_TAMPON][MAKS_TAMPON], int *renk, int *yol, int *uzunluk) {
    renk[u] = 1;   //gri
    yol[(*uzunluk)++] = u;
    for (int v = 0; v < cfg->tampon_sayisi; v++) {
        if (!kenar[u][v]) continue;
        if (renk[v] == 1) {
            //döngüyü v'den başlatıp yazıyoruz
            char metin[128] = "";
            int k = 0;
            while (yol[k] != v) k++;
            for (int j = k; j < *uzunluk; j++) {
                int n = strlen(metin);
                snprintf(metin + n, sizeof(metin) - n, "%c -> ", cfg->tamponlar[yol[j]].isim);
            }
            int n = strlen(metin);
            snprintf(metin + n, sizeof(metin) - n, "%c", cfg->tamponlar[v].isim);
            printf("Kaynak grafiği: döngüsel bağımlılık var (%s)\n", metin);
            return 1;
        }
        if (renk[v] == 0 && tampon_dfs(cfg, v, kenar, renk, yol, uzunluk)) return 1;
    }
    renk[u] = 2;   //siyah
    (*uzunluk)--;
    return 0;
}

int kaynak_grafi_analiz(const Config *cfg) {
    int kenar[MAKS_TAMPON][MAKS_TAMPON] = {{0}};
    for (int i = 0; i < cfg->thread_sayisi; i++) {
        const ThreadAyar *t = &cfg->threadler[i];
        if (t->girdi >= 0 && t->cikti >= 0) kenar[t->girdi][t->cikti] = 1;
    }

    int renk[MAKS_TAMPON] = {0};
    int yol[MAKS_TAMPON];
    for (int r = 0; r < cfg->tampon_sayisi; r++) {
        int uzunluk = 0;
        if (renk[r] == 0 && tampon_dfs(cfg, r, kenar, renk, yol, &uzunluk)) {
            if (cfg->kilitlenme_modu) {
                printf("  -> kilitlenme modunda tüketiciler bu tamponların kilitlerini zıt sırada isteyecek, kilitlenme bekleniyor\n");
            } else {
                printf("  -> normal modda tüketiciler aynı anda tek kilit tuttuğu için kilitlenme oluşmaz\n");
            }
            return 1;
        }
    }
    printf("Kaynak grafiği: döngüsel bağımlılık yok\n");
    return 0;
}


int kilitlenme_sayisi(void) { return kilitlenme_say;}
long cekisme_sayisi(int kaynak) { return cekisme[kaynak];}
double kilit_bekleme_ms(int tno) {return kilit_bekleme[tno];}
double veri_bekleme_ms(int tno) {return veri_bekleme[tno];}