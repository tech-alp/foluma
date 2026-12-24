# Sürüm 1.4

Bu sürüm yazma akışını tamamlar. İşlerin çoğu birbirini bekler.

{{plan-map source="main"}}
{{/plan-map}}

```foluma
{
  "schemaVersion": 1,
  "documentId": "plan-next",
  "blockId": "main",
  "type": "foluma.plan",
  "title": "Sürüm 1.4",
  "tasks": [
    {
      "id": "table",
      "status": "done",
      "note": "",
      "reviewed": false,
      "dependsOn": []
    },
    {
      "id": "narrow",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": []
    },
    {
      "id": "write",
      "status": "doing",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "table"
      ]
    },
    {
      "id": "align",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "table"
      ]
    },
    {
      "id": "keys",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "write",
        "align"
      ]
    },
    {
      "id": "export",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "align"
      ]
    },
    {
      "id": "move",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "narrow"
      ]
    },
    {
      "id": "audit",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "keys",
        "move"
      ]
    },
    {
      "id": "notes",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": []
    },
    {
      "id": "release",
      "status": "todo",
      "note": "",
      "reviewed": false,
      "dependsOn": [
        "audit",
        "notes"
      ]
    }
  ]
}
```

## Tablo modeli
<!-- foluma-task:table -->

Tablo hücrelerini belge modeline ekle.

## Dar pencerede pano
<!-- foluma-task:narrow -->

Sütunlar dar pencerede de okunur kalsın.

## Hücrede yazma
<!-- foluma-task:write -->

Hücreye tıklayınca metin yerinde düzenlensin.

## Sütun hizası
<!-- foluma-task:align -->

Sola, ortaya ve sağa hizalama eklensin.

## Klavye ile gezinme
<!-- foluma-task:keys -->

Tab ve ok tuşları hücreler arasında gezsin.

## Tablo dışa aktarma
<!-- foluma-task:export -->

Tablo hizasıyla birlikte HTML olarak çıksın.

## Kart taşıma
<!-- foluma-task:move -->

Kart, dar panoda menüden taşınsın.

## Ekran okuyucu denetimi
<!-- foluma-task:audit -->

Tablo ve pano VoiceOver ile baştan sona denensin.

## Sürüm notları
<!-- foluma-task:notes -->

Yenilikleri kullanıcı diliyle anlat.

## Sürümü çıkar
<!-- foluma-task:release -->

Paketi imzala ve yayımla.
