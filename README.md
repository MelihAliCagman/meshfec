# meshfec

Zayıf ve kayıplı ağlarda veriyi (örneğin canlı video) **eksiksiz ulaştırmak** için yazılmış küçük bir C++ projesi.

## Sorun nedir?

Veri ağda küçük paketler halinde gider ve bazı paketler yolda kaybolur. Bir video karesi 20 paketten oluşuyorsa, **tek bir paket bile eksikse kare bozulur**.

Kayıp küçük görünse de etkisi büyüktür:

| Her pakette kayıp ihtimali | 20 paketlik karenin eksiksiz ulaşma şansı |
|----------------------------|-------------------------------------------|
| %2                         | yaklaşık %67                              |
| %5                         | yaklaşık %36                              |

Paketler birkaç cihaz üzerinden atlayarak gidiyorsa (mesh ağ) durum daha da kötüdür, çünkü her adımda yeni kayıp olur.

## Çözüm

Gönderirken verinin yanına **yedek paketler** ekliyoruz. Alıcı, paketlerin bir kısmı kaybolsa bile yedeklerden eksik olanları hesaplayıp kareyi tamamlıyor. Kaybolan paketi tekrar istemeye gerek kalmıyor, bu yüzden gecikme de olmuyor.

Bu yönteme **ileri hata düzeltme (FEC)** denir. Projede kullanılan türü Reed-Solomon'dır: 20 veri paketine 8 yedek eklenirse, gelen 28 paketin **herhangi 20'si** kareyi kurmaya yeter.

## Sonuç

Bir karenin 6 cihaz atlayarak ulaşması simüle edildi. Her adımda paketlerin %2'si kayboluyor. 1000 kare gönderildi:

| Yedek paket | Eksiksiz ulaşan kare |
|-------------|----------------------|
| Yok         | %9                   |
| 4           | %87                  |
| 8           | %99.9                |

Yani **8 yedek paketle (%40 fazladan veri) neredeyse hiç kare kaybolmuyor.**

Kayıplar art arda geldiğinde (sinyal bir süre tamamen kesildiğinde) yedekler daha az işe yarıyor. Bu durumda daha çok yedek gerekiyor.

## Projede neler var?

- Kayıplı ağı taklit eden bir simülasyon
- Yedek paket üretip eksik veriyi geri kuran Reed-Solomon kodu
- Veriyi paketlere bölen, bozuk paketi CRC ile yakalayan ve kareyi yeniden birleştiren kod
- Cihazlar arasında en kısa yolu bulan ve yol koparsa yenisini arayan yönlendirme (AODV)

İlerleme ve adımların listesi için [YOL_HARITASI.md](YOL_HARITASI.md) dosyasına bakabilirsin.

## Çalıştırma

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure   # testler
./build/sim_mesh                             # yukarıdaki deney
```

## Klasörler

```
apps/               çalıştırılabilir programlar (deneyler)
include/meshfec/    kütüphane kodu
tests/              testler
```

Bu bir öğrenme projesidir: kod, her adımda kavram öğrenilerek yazılıyor.
