# Aynı iş, iki uygulama

Daino Notes ve Foluma'da başlık, seçim, blok taşıma ve düzenlemeyi aynı içerikle karşılaştır. Bu, Daino'nun varsayılan notunun kopyası değil; karşılaştırma için hazırlanmış örnek.

## Atölye hazırlığı

- [x] Mekânı ayır
- [ ] Katılımcılara bilgi ver
- [ ] Sunumu dene

Bu cümleden bir bölüm seç, sonra paragrafı başka bir bloğun altına taşı.

| İş | Durum |
| --- | --- |
| Mekân | Hazır |
| Sunum | Bekliyor |

~~~cpp
auto status = workshop.isReady() ? "ready" : "pending";
~~~

![Atölye akışı](foluma-demo-akis.svg)

## Pano farkı

Daino Notes'ta Task Board bloğu sütunları ve kartları birlikte saklar. Foluma'da pano ve harita aynı görevleri okuyan iki görünüm. Bunu görmek için 01-foluma-plan.md dosyasını aç.

[Kaynak: Daino'nun blok editörü makalesi](https://rubymamistvalove.com/block-editor)
