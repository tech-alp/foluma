# Foluma'yı Foluma'da bitirmek

Bu yaprak projenin gerçek geçmişi. Her damar bir commit, uzunluğu değişen satır, ucundaki nokta dokunulan dosya sayısı. Uçtaki dört tomurcuk henüz açılmadı.

![Her damarı bir commit olan yaprak, ucunda dört tomurcuk](yaprak.svg)
<!-- foluma-image: width=1040 -->

```foluma
{
  "schemaVersion": 1,
  "documentId": "foluma-kalan-isler",
  "blockId": "main",
  "type": "foluma.plan",
  "title": "Kalan işler",
  "stages": [
    { "id": "touch", "title": "1. Haritayı elle tut" },
    { "id": "polish", "title": "2. Kusurları kapat" },
    { "id": "debt", "title": "3. Borcu öde" },
    { "id": "upstream", "title": "4. Rengi kaynağa ver" }
  ],
  "tasks": [
    { "id": "drag", "status": "done", "note": "", "reviewed": false, "stage": "touch", "dependsOn": [],
      "subtasks": [
        { "id": "command", "title": "Konumu dosyaya yazan komut", "done": true },
        { "id": "pointer", "title": "Fareyle sürükleme ve hizalama", "done": true },
        { "id": "keys", "title": "Ok tuşlarıyla taşıma", "done": true },
        { "id": "undo", "title": "Tek adımda geri alma", "done": true }
      ] },
    { "id": "tidy", "status": "done", "note": "", "reviewed": false, "stage": "touch", "dependsOn": ["drag"] },
    { "id": "links", "status": "done", "note": "", "reviewed": false, "stage": "touch", "dependsOn": [] },
    { "id": "wide", "status": "done", "note": "", "reviewed": false, "stage": "polish", "dependsOn": [] },
    { "id": "board", "status": "done", "note": "", "reviewed": false, "stage": "polish", "dependsOn": [] },
    { "id": "corner", "status": "done", "note": "", "reviewed": false, "stage": "polish", "dependsOn": [] },
    { "id": "sharp", "status": "done", "note": "", "reviewed": false, "stage": "polish", "dependsOn": [] },
    { "id": "card", "status": "done", "note": "", "reviewed": false, "stage": "polish", "dependsOn": [] },
    { "id": "leak", "status": "done", "note": "", "reviewed": false, "stage": "debt", "dependsOn": [] },
    { "id": "qraft", "status": "todo", "note": "", "reviewed": false, "stage": "debt", "dependsOn": [] },
    { "id": "fab", "status": "todo", "note": "", "reviewed": false, "stage": "upstream", "dependsOn": [] },
    { "id": "unpatch", "status": "todo", "note": "", "reviewed": false, "stage": "upstream", "dependsOn": ["fab"] }
  ]
}
```

{{plan-map source="main"}}
{{/plan-map}}

## Kutuyu sürükle
<!-- foluma-task:drag -->

Harita artık resim gibi durmuyor, elinle diziyorsun. Aşağıdaki üç an önce çizildi, sonra aynen yapıldı.

![Üç an: kutuyu tut, sürükle, bırak](surukleme.svg)
<!-- foluma-image: width=1040 -->

Denemek için `02-kutu-surukleme.md` dosyasını aç ve bir kutuyu tut.

## Tidy up
<!-- foluma-task:tidy -->

Elle verilen bütün konumları tek adımda siler, haritayı yeniden Foluma dizer.

## Okları kutudan ayır
<!-- foluma-task:links -->

Elle dizilen haritada geri dönen ok kutunun arkasında kalıyordu, `Escape` yazısı da onunla kayboluyordu. Ok artık kutunun çevresinden geçiyor. Önce ve sonra:

![Önce: ok ikinci kutunun arkasından geçiyor](ok-kanit.png)
<!-- foluma-image: width=1040 -->

![Sonra: ok kutunun altından geçiyor ve yazısı okunuyor](ok-sonra.png)
<!-- foluma-image: width=1040 -->

## Geniş görsel
<!-- foluma-task:wide -->

Yukarıdaki yaprak 1040 piksel istiyor ve sütuna sığıyor. Kusur zaten kapanmış, liste eskiymiş.

## Panonun son kartı
<!-- foluma-task:board -->

En alttaki uzun sütun son kartına kadar tam görünüyor. Bu kusur da kapanmış.

## Onay kutusu köşesi
<!-- foluma-task:corner -->

Önce ortadaki seçildi, sonra bundan dönüldü: kutu Material 3 ölçüsünde, köşesi 2 px. Karar [soru kartlarında](03-soru-kartlari.md) duruyor. Kutular dokuz kat büyütüldü.

![Üç köşe seçeneği: bugün, öneri, daha yumuşak](onay-kutusu.svg)
<!-- foluma-image: width=1040 -->

## Keskin görsel
<!-- foluma-task:sharp -->

Görseller en çok 1040 pikselde çözüldüğü için Retina ekranda bulanıktı. Şimdi sütunun ekran pikseli kadar çözülüyor; fotoğraf kendi boyunu aşmıyor.

## Karttaki ham yorum
<!-- foluma-task:card -->

Görevde görsel varsa kart, görselin ayar satırını düz yazı olarak basıyordu. Şimdi yalnız görselin adını italik gösteriyor. Eski hali:

![Foluma'dan alınan gerçek görüntü: kartta foluma-image yorumu görünüyor](kart-kanit.png)
<!-- foluma-image: width=215 -->

## Seçim kutusu sızıntısı
<!-- foluma-task:leak -->

Kaynak Qavsi çıktı. Silinen kutu eski listesini yeniden dolduruyordu ve satırlar silinmeyi beklerken ikinci QML motoru çöküyordu. Qavsi düzeldi, Foluma'daki geçici önlem silindi.

## qraft'ın Qt yolu
<!-- foluma-task:qraft -->

`tools/configure.sh` silinmiş olan Qt 6.12.0 klasörünü gösteriyor.

## Kalemin rengi
<!-- foluma-task:fab -->

Sonradan oluşan düğme simge rengini okuyamıyor. Düzeltme Qavsi'nin kendi kodunda yapılacak.

![Renk yolu: bugün elle veriliyor, hedefte StyleReader okuyor](fab-rengi.svg)
<!-- foluma-image: width=1040 -->

## Renk yamasını sil
<!-- foluma-task:unpatch -->

Qavsi düzelince `DesktopFab.qml` içindeki renk satırı silinir.

## Pano

{{kanban source="main"}}
{{/kanban}}
