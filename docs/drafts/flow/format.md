# Akış haritası biçimi (taslak)

Durum: biçim 2026-12-23 tarihinde onaylandı, ayrıştırıcı, `foluma check` ve harita görünümü hazır.
Örnek: [note-flow.md](../../../tests/fixtures/note-flow.md).

## Kurallar

1. Belgede ` ```foluma ` ile açılan tek blok vardır ve `type` değeri `foluma.flow` olur.
   Zorunlu alanlar: `schemaVersion` (1), `documentId`, `blockId`, `type`, `title`, `steps`.
2. Her adımda `id`, `by` (adımı yapan) ve `gives` (çıktının kısa adı) bulunur.
   `next` isteğe bağlıdır: `to` bir adım kimliğidir, `label` okun üstündeki yazıdır. Geri dönen ok serbesttir. Bir adımdan aynı adıma tek ok gider.
3. Her adımın Markdown'da tam bir bölümü vardır: `#` ya da `##` başlık, hemen altında `<!-- foluma-step:ID -->`.
   Adımın adı yalnız başlıkta, açıklaması yalnız bölüm metninde durur. Adım numarası bölüm sırasından gelir.
4. Elle dizilen konum aynı yorum satırındadır: `<!-- foluma-step:send x=276 y=36 -->`.
   `x` ve `y` tam sayıdır ve birlikte yazılır. Haritada sürüklenen kutu yalnız kendi satırına yazılır; `Alt` ve ok tuşu da taşır. Konumu olmayan adımı Foluma dizer: adım, başka bir kutu üstüne bırakılmadıkça yerinde kalır. Dar sayfadaki ilk taşıma bütün konumları yazar, böylece görünen dizilim korunur. Hiçbir adımın konumu yoksa dar sayfada satırlar kısalır; konum varsa harita küçülerek sığar. `Tidy up` konumları siler.
5. Örnek veri normal kod bloğudur. Dilden sonraki `out` çıktıyı, `in` girdiyi gösterir.
   Adımda en çok bir `in` ve bir `out` olur. İşaretsiz kod bloğu açıklamanın parçasıdır.
6. `in` yoksa girdi, bu adıma ok veren önceki adımların `out` verisidir. Aynı veri iki kez yazılmaz.
7. Harita `{{flow source="main"}}` ve `{{/flow}}` satırlarının yerinde görünür.
8. Oynatma ilk bölümden başlar ve tek `next` okunu izler. Birden çok ok varsa durur, yolu kullanıcı seçer.

## Neden böyle

- Kimlik, başlık ve görünüm kuralları planla aynıdır. Öğrenilecek yeni şey `foluma-step`, `in` ve `out`.
- Konum JSON'da değil yorum satırındadır. Bir kutuyu taşımak git farkında tek satır olur.
- Foluma dışında okuyan kişi altı başlığı, açıklamaları ve örnek veriyi düz belge olarak görür.

## İlk sürümde yok

- Gerçek komut çalıştırma. `foluma poll` her seferinde değişen bir oturum kimliği ister, belgeye sabit yazılamaz.
  Eklenirse adım girdisi stdin'e verilir, stdout çıktı olur ve komut kabuksuz çalışır.
- Aynı belgede plan ve akış. Ayrıştırıcı bugün ikinci `foluma` bloğunu reddeder.
