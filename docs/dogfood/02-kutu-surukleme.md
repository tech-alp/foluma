# Bir kutuyu taşımak

Bu akış özellik yazılmadan önce çizildi. Şimdi oynatabilir ya da doğrudan bir kutuyu tutup sürükleyebilirsin.

```foluma
{
  "schemaVersion": 1,
  "documentId": "kutu-surukleme",
  "blockId": "main",
  "type": "foluma.flow",
  "title": "Bir kutuyu taşımak",
  "steps": [
    { "id": "hold", "by": "You", "gives": "box", "next": [{ "to": "follow" }] },
    { "id": "follow", "by": "Foluma", "gives": "position", "next": [{ "to": "drop" }] },
    { "id": "drop", "by": "You", "gives": "decision", "next": [{ "to": "write", "label": "drop" }, { "to": "hold", "label": "Escape" }] },
    { "id": "write", "by": "Foluma", "gives": "line", "next": [{ "to": "look" }] },
    { "id": "look", "by": "You", "gives": "choice", "next": [{ "to": "keep", "label": "keep" }, { "to": "tidy", "label": "Tidy up" }] },
    { "id": "keep", "by": "Foluma", "gives": "layout" },
    { "id": "tidy", "by": "Foluma", "gives": "clean map" }
  ]
}
```

{{flow source="main"}}
{{/flow}}

Klavyeyle taşımak için bir kutuya gel, `Alt` ve ok tuşuna bas. `Tidy up` haritayı yeniden Foluma'ya dizdirir, ⌘Z senin dizilimini geri getirir.

## Kutuyu tut
<!-- foluma-step:hold x=0 y=90 -->

Kutuya basıp fareyi birkaç piksel oynatırsın. Kısa tıklama eskisi gibi adımı seçer.

```json out
{ "step": "send", "from": { "x": 252, "y": 0 } }
```

## Harita izlesin
<!-- foluma-step:follow x=252 y=0 -->

Kutu parmağın altında gider, okları onunla uzar. Komşu kutunun hizasına yaklaşınca kılavuz çizgi görünür.

```json out
{ "step": "send", "x": 276, "y": 36, "guide": "write" }
```

## Bırak
<!-- foluma-step:drop x=504 y=90 -->

Bırakırsan yeri kesinleşir. Escape'e basarsan kutu eski yerine döner ve dosyaya dokunulmaz.

```text out
drop
```

## Tek satır yaz
<!-- foluma-step:write x=504 y=250 -->

Dosyada yalnız o adımın yorum satırı değişir. Git farkı da tek satırdır.

```diff out
- <!-- foluma-step:send -->
+ <!-- foluma-step:send x=276 y=36 -->
```

## Sonuca bak
<!-- foluma-step:look x=252 y=250 -->

Beğenirsen öyle kalır. Karıştıysa haritayı Foluma toplar.

```text out
keep
```

## Dizilim senin
<!-- foluma-step:keep x=0 y=250 -->

Belgeyi başkası açtığında haritayı senin dizdiğin gibi görür.

## Tidy up
<!-- foluma-step:tidy x=252 y=400 -->

Bütün konumlar tek adımda silinir. ⌘Z hepsini geri getirir.

```diff out
- <!-- foluma-step:send x=276 y=36 -->
+ <!-- foluma-step:send -->
```
