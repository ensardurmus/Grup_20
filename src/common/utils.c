#define _POSIX_C_SOURCE 200809L   /*clock_gettime ve nanosleep için gerekli*/
#include <time.h>
#include <errno.h>
#include "utils.h"

/*ORTAK YARDIMCI FONKSİYONLAR KISMI buraların açıklaması header kısmında utils.h ta imzaların üzerinde neler yaptığını açıkladık*/

/*başlangıç anı sadece bu dosyada görünür static yani*/
static struct timespec baslangic;


void zaman_baslat(void) {
    clock_gettime(CLOCK_MONOTONIC, &baslangic);
}


double simdi_ms(void) {
    struct timespec su_an;
    clock_gettime(CLOCK_MONOTONIC, &su_an);
    /*saniye farkı * 1000 + nanosaniye farkı /1e6 */
    return (su_an.tv_sec - baslangic.tv_sec) * 1000.0
         + (su_an.tv_nsec - baslangic.tv_nsec) / 1e6;
}


void uyku_ms(long ms) {
    struct timespec istek, kalan;
    istek.tv_sec  = ms / 1000;
    istek.tv_nsec = (ms % 1000) * 1000000L;
    /*nanosleep bir sinyalle yarıda kesilirse kalan süre kadar tekrar uyusun diye */
    while (nanosleep(&istek, &kalan) == -1 && errno == EINTR) {
        istek = kalan;
    }
}