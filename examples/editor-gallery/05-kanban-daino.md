# Kanban · Etkileşim örneği

```foluma
{
  "schemaVersion": 1,
  "documentId": "kanban-daino-demo",
  "blockId": "main",
  "type": "foluma.plan",
  "title": "Kanban · Etkileşim örneği",
  "tasks": [
    {
      "id": "reference",
      "status": "done",
      "note": "",
      "reviewed": true
    },
    {
      "id": "layout",
      "status": "todo",
      "note": "",
      "reviewed": false
    },
    {
      "id": "reorder",
      "status": "todo",
      "note": "",
      "reviewed": false
    },
    {
      "id": "padding",
      "status": "todo",
      "note": "",
      "reviewed": false
    },
    {
      "id": "theme",
      "status": "doing",
      "note": "",
      "reviewed": false
    },
    {
      "id": "drop",
      "status": "doing",
      "note": "",
      "reviewed": false
    },
    {
      "id": "undo",
      "status": "done",
      "note": "",
      "reviewed": false
    }
  ]
}
```

{{kanban source="main"}}
{{/kanban}}

## Daino referansını incele
<!-- foluma-task:reference -->

Başlık ve açıklamadan taşıma.

## Kart düzenini toparla
<!-- foluma-task:layout -->

Uzun kart açıklaması: kenarlardan kırpılmadan akmalı.

## Sıralamayı doğrula
<!-- foluma-task:reorder -->

Bu kartı diğer Açık kartının üstüne taşı.

## Kolon boşluklarını kontrol et
<!-- foluma-task:padding -->

Dar pencereyi dene.

## Açık ve koyu görünümü karşılaştır
<!-- foluma-task:theme -->

Pano ayarlarından çerçeveleri aç.

## Bırakma aralığını doğrula
<!-- foluma-task:drop -->

Kartı diğer kolondaki iki görevin arasına bırak.

## Geri almayı sına
<!-- foluma-task:undo -->

Başarılı bırakmadan sonra ⌘Z.
