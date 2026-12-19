# Yayın planı — okuma görünümü

```foluma
{
  "schemaVersion": 1,
  "documentId": "presentation",
  "blockId": "main",
  "type": "foluma.plan",
  "title": "Yayın planı",
  "tasks": [
    {"id": "a", "status": "todo", "note": "", "reviewed": false},
    {"id": "b", "status": "doing", "note": "Kayıt turu sürüyor.", "reviewed": true},
    {"id": "c", "status": "done", "note": "Kontrol tamamlandı.", "reviewed": true}
  ]
}
```

## Markdown okuma
<!-- foluma-task:a -->

### Yayın öncesi kontrol

**Tek belge**, *iki görünüm*. Durum ve notlar aynı geçmişi paylaşır.

- Başlıkları ve listeyi gözden geçir.
- `ctest --preset merce` sonucunu incele.

```cpp
if (session.canUndo()) {
    session.undo(revision);
}
```

[Qt belgeleri](https://doc.qt.io/qt-6/) host onayıyla açılır.

## Kaydı dene
<!-- foluma-task:b -->

### Kayıt akışı

1. Bir durum seç.
2. Notu uygula, geri al ve yinele.
3. Kaydet; yeniden açınca değişikliğin korunduğunu doğrula.

> Dışarıdan değişen dosyanın üzerine otomatik yazılmaz.

## Kontrol tamamlandı
<!-- foluma-task:c -->

Durum, renk yanında **✓** ve açık bir metinle de anlaşılır.
