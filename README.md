# Kilitlenme Tespitli Çok İş Parçacıklı Üretici–Tüketici Sistemi

Sakarya Üniversitesi Bilgisayar Mühendisliği Bölümü
2026–2027 Güz Dönemi İşletim Sistemleri Dersi Projesi

**Grup:** Grup20

| Ad Soyad | Öğrenci No |
| --- | --- |
| Muhammet Ensar DURMUŞ | G231210064 |
| Yusuf Alperen ÇAKIRBAŞ | G211210375 |
| Mustafa ABANOZ | B251210371 |

## Proje hakkında

Sınırlı tamponlar üzerinden haberleşen üretici ve tüketici iş parçacıklarından oluşan bir sistem.
POSIX thread (pthread), mutex ve koşul değişkenleriyle C dilinde yazıldı.

- Tampon boyutları, iş parçacıkları, bağlantılar ve zamanlamalar bir yapılandırma dosyasından okunur.
- Bazı tüketiciler aldıkları veriyi işleyip başka bir tampona üretebilir (örn. `B>C3>A`).
- Bir izleyici iş parçacığı her 100 ms'de bekleme grafiği (wait-for graph) kurup DFS ile döngü arar.
  Kilitlenme bulursa döngüsel beklemeyi, bloke olmuş iş parçacıklarını ve kaynak çekişmesini raporlar,
  döngüdeki bir iş parçacığını kurban seçerek kilitlenmeyi çözer.
- Program başlarken yapılandırmadan kaynak grafiği kurulur ve döngüsel bağımlılık varsa bildirilir.
- Program sonunda verim, ortalama bekleme süresi, bloke olma oranı, CPU kullanımı ve
  kilitlenme sıklığı yazdırılır.

Tasarımın ayrıntıları ve deney sonuçları `docs/REPORT.pdf` içinde.

## Gereksinimler

Linux ya da WSL (Ubuntu), `gcc` ve `make`:

```
sudo apt install build-essential
```

## Derleme

```
make          # derler, ureticituketici programını oluşturur
make clean    # derleme çıktılarını siler
```

## Çalıştırma

```
./ureticituketici <config_dosyası> [log_dosyası]
```

- Yalnızca config dosyası verilirse ayrıntılı log hem ekrana hem `log.txt` dosyasına yazılır.
- Log dosyası da verilirse ayrıntılı log sadece o dosyaya yazılır; ekranda yapılandırma,
  kilitlenme raporları, özet ve performans metrikleri görünür.

Örnek:

```
./ureticituketici configs/ornek.txt
./ureticituketici configs/deney3.txt sonuclar/deney3.log
```

## Yapılandırma dosyası

```
A[22]        //A tamponunun boyutu
B[12]        //B tamponunun boyutu
t:20         //çalışma süresi (saniye)
mod:normal   //normal ya da kilitlenme (isteğe bağlı, varsayılan normal)
P1>A         //P1 üreticisi A'ya üretir
A>C1         //C1 tüketicisi A'dan tüketir
B>C3>A       //C3 B'den tüketir ve A'ya üretir
P1:2         //P1 her 2 ms'de bir üretir
C1:2         //C1 her öğeyi 2 ms'de işler
```

`mod:kilitlenme` satırı eklenirse hem tüketip hem üreten tüketiciler girdi tamponunun kilidini
bırakmadan çıktı tamponunun kilidini ister. Böylece kilitleri zıt sırada alan tüketiciler arasında
kilitlenme oluşur (Deney 3).

Zamanlamalar milisaniye cinsinden olduğu için `sleep()` yerine (yalnızca tam saniye alır)
milisaniye hassasiyetinde `nanosleep()` kullanılmıştır.

## Deneyler

Raporun 2.c bölümündeki 5 deney ve 2 karşılaştırma deneyi `configs/` klasöründe:

| Dosya | Deney |
| --- | --- |
| `deney1.txt` | Düşük yük |
| `deney2.txt` | Yüksek yük |
| `deney3.txt` | Kilitlenme |
| `deney3_normal.txt` | Deney 3'ün yapısı, normal modda |
| `deney4.txt` | Darboğaz |
| `deney5.txt` | Döngüsel bağımlılık |
| `deney5_kilitlenme.txt` | Deney 5'in yapısı, kilitlenme modunda |

Hepsini sırayla çalıştırmak için (her biri 60 sn, toplam yaklaşık 8 dakika):

```
bash deneyler.sh
```

Terminal çıktıları `sonuclar/<deney>_cikti.txt` dosyalarına yazılır.

## Dizin yapısı

```
g231210064/
├── Makefile
├── README.md
├── deneyler.sh          tüm deneyleri çalıştıran betik
├── configs/             yapılandırma dosyaları
├── sonuclar/            deneylerin terminal çıktıları
├── docs/
│   └── REPORT.pdf
└── src/
    ├── main.c           başlatma, durdurma, özet ve metrikler
    ├── config.c/.h      yapılandırma ayrıştırıcı
    ├── buffer.c/.h      sınırlı tampon
    ├── producer.c/.h    üretici iş parçacığı
    ├── consumer.c/.h    tüketici iş parçacığı
    ├── deadlock.c/.h    kilitlenme tespiti ve kaynak grafiği
    ├── baglam.h         iş parçacığı bağlam yapısı
    └── common/
        ├── utils.c/.h   zaman ölçümü ve ms uyku
        └── logger.c/.h  thread-safe loglama
```