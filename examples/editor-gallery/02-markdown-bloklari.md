# Markdown blokları

Bu belge yalnızca standart Markdown ve GFM özelliklerini kullanır. Kanban ve harita açılmaz.

## Editör galerisi

Bu alanda **kalın**, *italik* ve `satır içi kod` içeren metni seç. İki paragraf boyunca seçim yapıp bir not eklemeyi de dene.

> Not eklemek dosyayı değiştirmez. Düzenlemeyi ancak kaydedince bu kopyaya yazarsın.

- [x] Planı aç
- [ ] Bir blok ekle, sürükle ve geri al
- [ ] Bir metin seçip inceleme kuyruğuna not bırak

| Kontrol | Beklenen |
| --- | --- |
| Kanban | Durum değişir |
| Plan Haritası | Bağımlılık okları görünür |

![Plan görünümü: Taslak, Uygulama, Doğrulama](foluma-demo-akis.svg)

## Kod bloğu · C++

```cpp
// Çevrimdışı taramayı kuyruğa al
auto result = queue.append(scan);
if (result.ok()) {
    return Status::Pending;
}
return Status::Failed;
```
