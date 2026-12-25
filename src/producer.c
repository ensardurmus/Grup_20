//üretici threadin döngüsü
 
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include "producer.h"
#include "baglam.h"
#include "common/utils.h"
#include "common/logger.h"

void *uretici_calis(void  *arg) {
	//void* olarak gelen adresi asıl haline çevirme
	ThreadBaglam *b = (ThreadBaglam *)arg;
	const char *id = b->ayar->id;

	unsigned int tohum = (unsigned int)simdi_ms() ^ (unsigned int)(size_t)b;


	log_yaz("%s basladi uretici %c tamponuna %d ms aralikla", id,b->cikti->isim, b->ayar->aralik_ms);

	//atomic_load bayrağı okuyoruz main başka threadde yazdığı için düz int okumak güvenli olmazdı 
	while(atomic_load(b->calisiyor)) {
		int deger = rand_r(&tohum) % 1000;
		log_yaz("%s %d üretti", id, deger);

		//tampon doluysa tampon_ekle icinde bekliyoruz
		//program bitip tampon kapatıldıysa -1 dönüyor ve döngüden çıkıyor 
		if(tampon_ekle(b->cikti, deger, b->no) != 0) break;
		b->uretilen++;

		//bir sonraki üretime kadar bekliyoruz 
		uyku_ms(b->ayar->aralik_ms);
		
	}
		log_yaz("%s sonlandı (%ld öğe üretti)", id, b->uretilen);
	return NULL;
}