//her üretici tüketici threadine verdiğimiz bilgileri tek bir yapıda topluyoruz

#ifndef BAGLAM_H
#define BAGLAM_H

#include <stdatomic.h>
#include "config.h"
#include "buffer.h"

typedef struct {
	int no; //thread numarası
	const ThreadAyar *ayar; //configten gelen id tür ve aralık bilgisi
	Tampon *girdi; //tukettiği tampon yoksa null
	Tampon *cikti; //ürettiği tampon yoksa null
	int kilitlenme_modu; //1 ise tüketici girdi kildiini tutarken çıktı kilidni istiyor 
	atomic_int *calisiyor; //0 olunca thread donguden cıkıyor
	long uretilen;//bu threadin tampona eklediği öğe sayısı
	long tuketilen;//bu threadin tampondan aldığı öğre sayısı
	//sayaçlara sadece kendi threadi yazıyor 
	long geri_alma;
}ThreadBaglam;

#endif