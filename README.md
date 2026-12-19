# meshfec

Taktik mesh ağlar için kayba dayanıklı veri/video iletimi. UDP üzerinde ileri hata düzeltme
(Reed-Solomon FEC), kayıplı kanal simülasyonu ve ileride ad-hoc yönlendirme. C++17, harici
bağımlılık yok.

> Geliştirme sürüyor. Adım adım ilerliyoruz, güncel durum için [YOL_HARITASI.md](YOL_HARITASI.md).

## Problem

Bir video karesi onlarca UDP paketine bölünür ve ancak **hepsi** ulaşırsa çözülebilir. Küçük
kayıplar bile kareleri öldürür:

| Paket kaybı | 25 paketlik karenin ulaşma oranı |
|-------------|----------------------------------|
| %1          | %78                              |
| %5          | %28                              |
| %10         | %7                               |

TCP yeniden gönderim yüzünden gecikmeyi artırır. Çözüm: `k` veri paketine `m` yedek paket eklemek.
Reed-Solomon ile alınan `k+m` paketin **herhangi** `k` tanesi kareyi geri kurmaya yeter.

```
kare -> k veri paketi -> [FEC kodla] -> k+m paket -> [kayıplı kanal] -> [FEC çöz] -> kare
```

## Derleme

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Her `apps/*.cpp` ve `tests/test_*.cpp` ayrı bir program olur, boş dosyalar atlanır.

## Yapı

```
apps/               çalıştırılabilir programlar
include/meshfec/    header-only kütüphane
tests/              testler
YOL_HARITASI.md     adımlar ve ilerleme
```

## Not

Bu bir öğrenme projesidir: kod, her adımda kavram öğrenilerek elle yazılıyor.
