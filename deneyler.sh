#!/bin/bash
#deneyler.sh
#bölüm 2.c'deki 5 deneyi ve 2 karşılaştırma deneyini sırayla çalıştırıyoruz
#her deneyin ayrıntılı logu sonuclar/<deney>.log, terminal çıktısı sonuclar/<deney>_cikti.txt dosyasına yazılıyor
#her deney 60 saniye sürdüğü için tamamı yaklaşık 7-8 dakika sürüyor
#kullanım: ./deneyler.sh            (hepsi)
#          ./deneyler.sh deney3     (sadece biri)

#bir komut hata verirse betiği durduruyoruz
set -e

make

mkdir -p sonuclar

if [ $# -gt 0 ]; then
    deneyler="$@"
else
    deneyler="deney1 deney2 deney3 deney3_normal deney4 deney5 deney5_kilitlenme"
fi

for d in $deneyler; do
    echo "=============================================="
    echo " $d çalışıyor (configs/$d.txt)"
    echo "=============================================="
    #tee çıktıyı hem ekrana basıyor hem dosyaya yazıyor
    ./ureticituketici "configs/$d.txt" "sonuclar/$d.log" | tee "sonuclar/${d}_cikti.txt"
    echo
done

echo "Tüm deneyler bitti, sonuçlar sonuclar/ klasöründe."
