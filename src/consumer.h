//tüketici threadin fonksiyonu

#ifndef CONSUMER_H
#define CONSUMER_H

//tüketici threadin ana fonksiyonunu pthread_create ile başlatıyoruz
//girdi tamponundan öğre alıp aralik_ms kadar işliyoruz 
//cikti tamponu tanımlıysa işlediğimiz öğeyi oraya ekliyoruz
void *tuketici_calis(void *arg);

#endif