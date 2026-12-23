# Not gönderme akışı

Bir notun ajana gidip belgeye değişiklik olarak dönmesi altı adım sürer.
Oynat, verinin adımdan adıma nasıl geçtiğini izle.

```foluma
{
  "schemaVersion": 1,
  "documentId": "note-flow",
  "blockId": "main",
  "type": "foluma.flow",
  "title": "Not gönderme akışı",
  "steps": [
    { "id": "write", "by": "You", "gives": "note", "next": [{ "to": "send" }] },
    { "id": "send", "by": "Foluma", "gives": "request", "next": [{ "to": "draft" }] },
    { "id": "draft", "by": "Agent", "gives": "edits", "next": [{ "to": "show" }] },
    { "id": "show", "by": "Foluma", "gives": "suggestion", "next": [{ "to": "decide" }] },
    { "id": "decide", "by": "You", "gives": "decision", "next": [{ "to": "save" }, { "to": "write", "label": "rejected" }] },
    { "id": "save", "by": "Foluma", "gives": "saved text" }
  ]
}
```

{{flow source="main"}}
{{/flow}}

## Notu yaz
<!-- foluma-step:write x=24 y=36 -->

Belgede bir yer seçip ne değişsin istediğini yazarsın.

```text in
Kararlar aşağıda, açık işler panoda.
```

```json out
{
  "quote": "Kararlar aşağıda, açık işler panoda.",
  "comment": "Bu cümleyi ikiye böl"
}
```

## Notu ajana ver
<!-- foluma-step:send x=276 y=36 -->

Foluma bekleyen notları ve ilgili blokları tek istekte toplar.

```json out
{
  "requestId": "r7",
  "notes": [{ "comment": "Bu cümleyi ikiye böl" }],
  "blocks": [{ "blockId": "b5", "markdown": "Kararlar aşağıda, açık işler panoda." }]
}
```

## Öneri hazırla
<!-- foluma-step:draft x=528 y=36 -->

Ajan bloğun yeni metnini yazar. Belgeye dokunmaz.

```json out
{
  "requestId": "r7",
  "edits": [{ "blockId": "b5", "markdown": "Kararlar aşağıda. Açık işler panoda." }]
}
```

## Öneriyi göster
<!-- foluma-step:show x=528 y=210 -->

Foluma isteğin numarasını denetler, eski ve yeni metni yan yana koyar.

```diff out
- Kararlar aşağıda, açık işler panoda.
+ Kararlar aşağıda. Açık işler panoda.
```

## Karar ver
<!-- foluma-step:decide x=276 y=210 -->

Kabul edersen belge değişir. Reddedersen yeni bir not yazarsın.

```text out
Accept
```

## Belgeye yaz
<!-- foluma-step:save x=24 y=210 -->

Değişiklik belgeye tek adım olarak yazılır. ⌘Z hepsini geri alır.

```text out
Kararlar aşağıda. Açık işler panoda.
```
