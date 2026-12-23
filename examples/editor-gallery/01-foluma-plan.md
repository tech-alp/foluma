# Foluma · Editör geliştirme planı

Bu plan yalnızca arayüz ve veri akışı örneğidir; ürünün gerçek ilerlemesini temsil etmez.

```foluma
{
  "schemaVersion": 1,
  "documentId": "plan-map-example",
  "blockId": "main",
  "type": "foluma.plan",
  "title": "Editör geliştirme · Örnek plan",
  "stages": [
    {
      "id": "base",
      "title": "Temel yapı"
    },
    {
      "id": "interaction",
      "title": "Etkileşim"
    },
    {
      "id": "validation",
      "title": "Doğrulama"
    },
    {
      "id": "delivery",
      "title": "Teslim"
    }
  ],
  "tasks": [
    {
      "id": "markdown",
      "status": "done",
      "note": "",
      "reviewed": false,
      "stage": "base",
      "dependsOn": []
    },
    {
      "id": "card",
      "status": "done",
      "note": "",
      "reviewed": false,
      "stage": "base",
      "dependsOn": [
        "markdown"
      ]
    },
    {
      "id": "drag",
      "status": "doing",
      "note": "Kenar kaydırma ve bırakma geri bildirimini birlikte doğrula.",
      "reviewed": false,
      "stage": "interaction",
      "dependsOn": [
        "card"
      ],
      "subtasks": [
        {
          "id": "threshold",
          "title": "Sürükleme eşiği",
          "done": true
        },
        {
          "id": "target",
          "title": "Hedef sütun vurgusu",
          "done": true
        },
        {
          "id": "scroll",
          "title": "Kenar kaydırma",
          "done": false
        },
        {
          "id": "animation",
          "title": "Bırakma animasyonu",
          "done": false
        }
      ]
    },
    {
      "id": "keyboard",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "stage": "interaction",
      "dependsOn": [
        "card"
      ]
    },
    {
      "id": "tests",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "stage": "validation",
      "dependsOn": [
        "drag",
        "keyboard"
      ]
    },
    {
      "id": "handoff",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "stage": "delivery",
      "dependsOn": [
        "tests"
      ]
    }
  ]
}
```

## Hızlı demo · tablo ve kod

Tabloda bir hücreye tıkla ve yaz; Tab sonraki hücreye geçer. Kod bloğuna tıkla: ham Markdown açılır. Escape ile önizlemeye dön.

| Kontrol | Beklenen |
| --- | --- |
| Kanban | Durum değişir |
| Plan Haritası | Bağımlılık okları görünür |

```cpp
// Çevrimdışı taramayı kuyruğa al
auto result = queue.append(scan);
if (result.ok()) {
    return Status::Pending;
}
return Status::Failed;
```

{{kanban source="main"}}
{{/kanban}}

Aynı görevlerin bağımlılıkları:

{{plan-map source="main"}}
{{/plan-map}}

## Markdown modeli
<!-- foluma-task:markdown -->

Markdown dosyasını ayrıştır ve iç modeli oluştur.

## Kart bileşeni
<!-- foluma-task:card -->

Plan kartının görsel bileşenini geliştir.

## Sürükle & bırak
<!-- foluma-task:drag -->

Kartı sütunlar arasında taşı.

## Klavye erişimi
<!-- foluma-task:keyboard -->

Klavye ile taşıma, odak yönetimi ve kısayolları ekle.

## Etkileşim testleri
<!-- foluma-task:tests -->

Sürükle & bırak ve klavye akışlarını test et.

## Handoff hazırla
<!-- foluma-task:handoff -->

Dokümantasyon ve teslim notlarını hazırla.

## Editör galerisi

Bu alanda **kalın**, *italik* ve `satır içi kod` içeren metni seç. İki paragraf boyunca seçim yapıp bir not eklemeyi de dene.

> Not eklemek dosyayı değiştirmez. Düzenlemeyi ancak kaydedince bu kopyaya yazarsın.

- [x] Planı aç
- [ ] Bir blok ekle, sürükle ve geri al
- [ ] Bir metin seçip inceleme kuyruğuna not bırak

![Plan görünümü: Taslak, Uygulama, Doğrulama](foluma-demo-akis.svg)
