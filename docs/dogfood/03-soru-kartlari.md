# Soru kartlarıyla karar vermek

Ajan soruyu belgeye yazar, sen kartı seçersin. Yapılan seçim dosyada `[x]` olarak durur. Ekleme sorusu gerçekten açık, ötekiler bu eklentinin kendi kararları.

## Sırada hangi iş olsun?
<!-- foluma-question:next suggest=1 answered -->

Üçü de [kalan işler](01-kalan-isler.md) listesinde bekliyor.

- [x] **Keskin görsel** PNG görseller tam genişlikte bulanık çıkıyor.
  ![Bulanık ve keskin biçim](sorular/is-keskin.svg)
- [ ] **Seçim kutusu sızıntısı** Kapanan her kutu arkada bir `StyleReader` bırakıyor.
  ![Arkada kalan kutular](sorular/is-sizinti.svg)
- [ ] **Kalemin rengi** Düzeltme Qavsi'de, bu yüzden bir PR gerekir.
  ![Renksiz ve renkli kalem](sorular/is-kalem.svg)

## Soruyu sen de ekleyebilmeli misin?
<!-- foluma-question:insert suggest=2 -->

Bugün soruyu ajan ya da sen Markdown olarak yazıyorsunuz.

- [ ] **Ekle menüsünden** Menüye "Soru" gelir. Seçenekleri düzenleyen bir ekran da gerekir.
- [ ] **Şimdilik Markdown yeter** Soruyu çoğunlukla ajan sorar.

## Kartlar nasıl dizilsin?
<!-- foluma-question:look suggest=1 answered -->

- [x] **Yan yana kart** Görsel üstte, ad altta. Seçenekleri tek bakışta karşılaştırırsın.
  ![](sorular/dizilim-kart.svg)
- [ ] **Alt alta satır** Metin solda, küçük görsel sağda.
  ![](sorular/dizilim-satir.svg)
- [ ] **Tek tek** Bir soru, büyük görsel, sonra sıradaki.
  ![](sorular/dizilim-tek.svg)

## Cevaplar ajana ne zaman gitsin?
<!-- foluma-question:send suggest=1 answered -->

- [x] **Hepsi birlikte** Cevaplar altta birikir, tek düğmeyle gider.
  ![](sorular/gonder-birlikte.svg)
- [ ] **Kart kart** Her kartın kendi düğmesi olur, ajan hemen başlar.
  ![](sorular/gonder-tek.svg)

## Gönderilen soru nasıl görünsün?
<!-- foluma-question:after suggest=1 answered -->

- [x] **Tek satıra insin** Soru ve cevabın kalır, seçenekler kapanır.
  ![](sorular/sonra-satir.svg)
- [ ] **Açık kalsın** Seçtiğin belirgin, ötekiler soluk durur.
  ![](sorular/sonra-acik.svg)

## Onay kutusunun köşesi nasıl olsun?
<!-- foluma-question:corner suggest=2 answered -->

- [x] **Bugünkü** Dış 2 px, iç keskin.
  ![](sorular/kose-bugun.svg)
- [ ] **Yumuşak** Dış 4 px, iç 2 px. Etiketlerle aynı köşe.
  ![](sorular/kose-yumusak.svg)
- [ ] **Daha yumuşak** Dış 6 px, iç 4 px. Yuvarlak düğmeye yaklaşır.
  ![](sorular/kose-yuvarlak.svg)

## Onay kutuları

Kararın sonucu bu kutularda görünür.

- [x] Köşe Material 3 ölçüsünde
- [ ] Boş kutu da aynı köşede
