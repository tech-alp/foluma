---
version: alpha
name: Foluma
description: Foluma masaüstü uygulamasının ve belge görünümlerinin tasarım dili.
colors:
  surfaceDim: "#0f0f0f"
  surface: "#181818"
  surfaceContainerHigh: "#222222"
  surfaceContainerHighest: "#2b2b2b"
  popup: "#262626"
  hover: "#ededed12"
  surfaceForeground: "#ededed"
  bodyForeground: "#c2c2c2"
  surfaceVariantForeground: "#9b9b9b"
  accentTint: "#2a342f"
  accentTintForeground: "#a9ffd7"
  secondaryContainer: "#383838"
  secondaryContainerForeground: "{colors.surfaceForeground}"
  outline: "#757575"
  outlineVariant: "#ffffff17"
  primary: "#8dd5b3"
  primaryForeground: "#003826"
  primaryContainer: "#005138"
  primaryContainerForeground: "#a8f2ce"
  error: "#ffb4ab"
  errorForeground: "#690005"
  errorContainer: "#463735"
  errorContainerForeground: "#ffb4ab"
  inverseSurface: "#ededed"
  inverseSurfaceForeground: "#181818"
typography:
  ui:
    fontFamily: Inter Variable
    fontSize: 13px
    fontWeight: 450
  uiStrong:
    fontFamily: Inter Variable
    fontSize: 13px
    fontWeight: 550
  small:
    fontFamily: Inter Variable
    fontSize: 12px
    fontWeight: 450
  chat:
    fontFamily: Inter Variable
    fontSize: 14px
    fontWeight: 450
  chatStrong:
    fontFamily: Inter Variable
    fontSize: 14px
    fontWeight: 550
  title:
    fontFamily: Inter Variable
    fontSize: 18px
    fontWeight: 600
rounded:
  extraSmall: 4px
  small: 8px
  medium: 12px
  large: 16px
  extraLarge: 28px
  extraExtraLarge: 32px
spacing:
  unit: 4px
  small: 8px
  medium: 16px
  large: 24px
  extraLarge: 32px
components:
  button-key:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.primaryForeground}"
    typography: "{typography.uiStrong}"
    rounded: "{rounded.small}"
    height: 32px
  button-quiet:
    textColor: "{colors.surfaceVariantForeground}"
    typography: "{typography.uiStrong}"
    rounded: "{rounded.small}"
    height: 32px
  button-danger:
    textColor: "{colors.error}"
    typography: "{typography.uiStrong}"
    rounded: "{rounded.small}"
    height: 32px
  button-danger-key:
    backgroundColor: "{colors.error}"
    textColor: "{colors.errorForeground}"
    typography: "{typography.uiStrong}"
    rounded: "{rounded.small}"
    height: 32px
  button-key-icon:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.primaryForeground}"
    rounded: "{rounded.small}"
    size: 32px
  fab:
    backgroundColor: "{colors.primaryContainer}"
    textColor: "{colors.primaryContainerForeground}"
    rounded: "{rounded.medium}"
    size: 40px
  tool:
    textColor: "{colors.bodyForeground}"
    typography: "{typography.uiStrong}"
    rounded: "{rounded.small}"
    size: 28px
  tool-hover:
    backgroundColor: "{colors.hover}"
  tool-active:
    backgroundColor: "{colors.secondaryContainer}"
  menu-row:
    textColor: "{colors.surfaceForeground}"
    typography: "{typography.ui}"
    rounded: "{rounded.small}"
    height: 30px
  menu-row-hover:
    backgroundColor: "{colors.hover}"
  raised-card:
    backgroundColor: "{colors.popup}"
    rounded: "{rounded.medium}"
---

# Foluma

## Overview

Foluma, insanın ve ajanın aynı Markdown planı üzerinde çalıştığı masaüstü uygulamasıdır.
Belge ekranın sahibidir, araçlar gerekince görünür.
Bir düğmenin ne açtığı basmadan anlaşılır ve her sık işin klavye yolu vardır.

## Colors

Yüzeyler ve yazılar nötr gridir.
Yalnız vurgu rolleri (`primary` ailesi) kullanıcının ayarlarda seçtiği tohum renkten üretilir; buradaki değerleri marka tohumu verir.
Bu yüzden vurguyu her zaman rol adıyla iste.

- Pencere zemini `surfaceDim`, sayfa `surface`, sayfadaki alanlar ve balonlar `surfaceContainerHigh`.
- Başlık ve denetim yazısı `surfaceForeground`, akan metin `bodyForeground`, ikincil bilgi `surfaceVariantForeground`.
- Üzerine gelinen öğe `hover`, listede seçili öğe `secondaryContainer`.
- Yüzen ana eylem `primaryContainer`, ajan simgesi ve eklenen metin gibi sakin vurgu `accentTint` kullanır.
- İşi silen eylem `error` ailesini kullanır.

Belge ve eklenti görünümleri rengini, yazı tipini ve köşesini yalnız `ViewTheme` üzerinden alır.

## Themes

Varsayılan tema koyudur. Açık temada roller aynı kalır, değerler değişir:

| Token | Açık |
|---|---|
| surfaceDim | `#f1f1f1` |
| surface | `#ffffff` |
| surfaceContainerHigh | `#f5f5f5` |
| surfaceContainerHighest | `#ececec` |
| popup | `#ffffff` |
| hover | `#1a1a1a0d` |
| surfaceForeground | `#1a1a1a` |
| bodyForeground | `#4d4d4d` |
| surfaceVariantForeground | `#6b6b6b` |
| secondaryContainer | `#e4e4e4` |
| secondaryContainerForeground | `#1a1a1a` |
| outline | `#8a8a8a` |
| outlineVariant | `#00000017` |
| primary | `#1f6a4e` |
| primaryForeground | `#ffffff` |
| primaryContainer | `#a8f2ce` |
| primaryContainerForeground | `#005138` |
| accentTint | `#dde9e4` |
| accentTintForeground | `#18523c` |
| error | `#ba1a1a` |
| errorForeground | `#ffffff` |
| errorContainer | `#f6e1e1` |
| errorContainerForeground | `#9b1616` |
| inverseSurface | `#1a1a1a` |
| inverseSurfaceForeground | `#ffffff` |

## Typography

- Kabuk, menü ve paneller `ui` kullanır; düğme ve araç yazısı `uiStrong`.
- Kısayol, zaman ve alt satır gibi ikincil bilgi `small` kullanır.
- Konuşma metni `chat`, konuşma başlıkları `chatStrong` kullanır.
- Soru soran pencerenin başlığı `title` kullanır.
- Belgenin yazı tipi, boyutu ve satır genişliği okuyanın seçimidir; kabuk ölçekleri belgeye uygulanmaz.

Ara ağırlıklar yalnız `DesktopTheme.face()` ile doğru çizilir.

## Layout

Boşluğu `spacing` adlarıyla ver; kodda karşılıkları `spacingUnit`, `spacingSmall`, `spacingMedium`, `spacingLarge` ve `spacingExtraLarge`.

Sol panelin düğmesi macOS düğmelerinin hemen yanında durur ve panel açılıp kapanınca yer değiştirmez.
Panel açıkken sayfa, çevresinde boşluk olan bir karttır. Panel kapanınca zemini pencereyi kaplar; içeriğinin kenar boşlukları değişmez.
Tam ekranda macOS düğmeleri gizlenir ve panel düğmesi başa gelir.

## Elevation & Depth

Pencerenin üstünde duran menü, palet, açılır pencere ve araç çubuğu `RaisedCard` yüzeyini kullanır.
Zemini, ince kenarı ve gölgeyi bu bileşen verir.

## Shapes

Pencerenin üstünde duran yüzey `medium`, içindeki satır, alan ve araç `small` köşe alır; aralarında `unit` boşluk kalır.
Düğmeler tam yuvarlak değildir; Qavsi'nin `square` biçimiyle `small` köşe alır.
Etiket gibi küçük parçalar `extraSmall` alır. Onay kutusunu Qavsi çizer; köşesi ve boyu Material 3 ölçüsünde kalır. Numara, durum rozeti ve bağlantı noktası tam yuvarlaktır.
Belge, pano, harita ve akış da bu kurala uyar: sütun, kart ve panel `medium`, içindeki düğme, alan ve satır `small`.
Belge ve eklentiler bu değerleri `ViewTheme`'den alır: `radius`, `radiusSmall`, `radiusExtraSmall`.

## Motion

Kullanıcı azaltılmış hareketi seçtiğinde geçişler ve bildirim animasyonları süresiz, anında olur.

## Components

Bir denetimin rengini, köşesini ve durumlarını Qavsi Material3 tarifi verir; Foluma tarifi seçer ve gerekirse ölçüyü ayarlar.

- **Karar düğmesi** (`DesktopButton`): Yüzeyin ana eylemi `key` alır. Vazgeçme eylemi gri kalır. İşi silen eylem `danger` alır.
- **Ana simge düğmesi** (`KeyIconButton`): Yüzeyin ana eylemini yalnız simgeyle gösterir. Araç çubuğunda 32, mesaj alanında 28 px.
- **Yüzen düğme** (`DesktopFab`): Sayfanın tek ana eylemidir. Belgeyi okurken kalemdir; düzenlerken yerini araç çubuğuna bırakır.
- **Görünüm düğmesi** (`ViewButton`): `Primary`, `Normal` ya da `Quiet` rolünü alır. Tarif vermeyen host'ta `ViewTheme` renkleriyle, 32 px boyunda çizilir.
- **Araç** (`DesktopTool`): Boyu 28 px; satır içinde 24, yüzen araç çubuğunda 32 px. Sessiz simge düğmesidir; zemini yalnız üzerine gelince ya da etkinken görünür. İpucu aracın adını ve kısayolunu söyler. Menü açan araç bunu okla gösterir.
- **Menü satırı** (`MenuRow`, yerel menüde `DesktopMenuItem`): İçeriğini `MenuRowContent` çizer. Simge, ad ve kısayol sırasıyla dizilir.
- **Simge** (`DesktopGlyph`): Phosphor adını alır ve rengini rol adından boyar.
- **Tablo** (`DocumentTable`): Çerçevesi `radiusMedium` köşeli, satır ve sütun çizgileri `outlineVariant` rengindedir. Başlık satırı `surfaceContainerHigh` üzerinde durur ve sütununun hizasını alır.
- **Bildirim** (`DesktopToasts`): `inverseSurface` üzerinde kısa mesajdır; geri alma önerisi bir sonraki düzenlemeyle kapanır.

### Eklenti görünümleri

Eklenti ne istediğini söyler, nasıl çizileceğine host karar verir. Görünüm üç katmandan gelir:

1. **Kendi çizimi** (kart, düğüm, ok): Rengi, yazı tipini ve köşeyi `ViewTheme`'den alır.
2. **Rolü olmayan denetim** (menü, anahtar, metin alanı): StyleKit denetimini tarif adı yazmadan kullanır; host'un stili çizer.
3. **Rolü olan denetim**: `Foluma.Editor` bileşenini kullanır ve yalnız rolü söyler. Düğme için `ViewButton`, yalnız simgeli düğme için `ViewIconButton`, simge için `ViewIcon`, açılan menü ya da küçük pencerenin zemini için `ViewCard`, menü satırı için `ViewMenuItem` vardır. İpucunu `ViewIconButton` kendi açar.

Haritada renk durumu söyler: şimdi başlayabilen ya da sırada olan öğe `currentContainer`, kullanıcının seçtiği öğe `selectionContainer` alır. Seçim yapılınca onun yolunda olmayan öğeler solar. Harita sayfaya sığar; kendi kaydırması ve yakınlaştırması yoktur. Akış haritasında kutu sürüklenir: eski yeri kesik çizgiyle kalır, başka kutuyla hizalanınca `actionPrimary` kılavuz çizgisi görünür ve kutu oraya oturur. Ok, kutunun üstünden geçmez. Harita zemini `surfaceContainer`, üstündeki kart `surfaceCanvas` rengindedir. Ajanın değiştirmek istediği adım `actionPrimary` etiket taşır.

Görselin açıklaması görselin altında ortada durur, genişliğini aşmaz ve soluk renktedir. Boş açıklama okurken yer tutmaz.

`^` ile başlayan paragrafın ilk harfi üç satır boyunda, metnin yazı tipinde ve kalın durur. Üstü ilk satırın büyük harfiyle, altı üçüncü satırla hizalanır. Ç gibi kuyruklu harfin yanında dört satır durur. Paragraf yazılırken harf normal boyuna döner.

Soru kartında kutu `surfaceContainer`, seçenek `surfaceCanvas` ve `radiusSmall` alır. Seçilen kart `currentContainer` zemin ve 2 px `actionPrimary` çerçeveyle ayrılır; `Öneri` etiketi seçim değildir. Seçmek göndermez: cevaplar kalemle aynı satırda birikir ve birlikte gider; düzenlerken bu satır araç çubuğunundur. Gönderilen soru tek satıra iner. Görselli seçenekler 560 px'ten geniş yerde yan yana, ötekiler alt alta durur. Resme basmak seçmez, onu pencerenin üstünde büyütür; seçenekler orada aynı yerde değişir.

Eklenti Qavsi'yi içe aktarmaz ve `StyleVariation` adı yazmaz. Rol ile tarif adını masaüstünde yalnız `DesktopDocument.qml` eşler; Qavsi simgesini, açılan kartı ve ipucunu da o verir. Eklenti simgeyi Phosphor adıyla ister, kendi SVG dosyasını ya da elle çizilmiş yolunu taşımaz.

### Plan gezintisi ve Kanban

Sol panel araması her zaman `surfaceContainerHigh` yüzeyi üzerinde görünür; klavye ipucu `surfaceContainerHighest` zeminde, odak halkası `primary` rengindedir. Seçili satır `secondaryContainer` alır. Belge simgesi ile katlama denetimi ayrı kalır; görevler ince bir ağaç çizgisiyle plana bağlanır. Yalnız açık ve genişletilmiş plan, görev modelinden gelen tamamlanan/toplam sayıyı ve ince ilerleme çubuğunu gösterir. Arama sırasında çubuk yer tutmaz.

Kanban sütunu `surfaceContainer`, kartı `surfaceCanvas` ve ince `outlineSubtle` çerçeve alır. Başlık; durum simgesi, ad ve küçük sayaçtan oluşur. Dar görünümde aynı başlık korunur, sütunlar alt alta gelir. Kart başlığı tamamlandığında solmaz; durum simgesi ve grup adı anlamı taşır. Tamamlanmış kartlarda `statusSuccessContainer`/`statusSuccessContent`, çalışılan kartlarda `statusActiveContainer`/`statusActiveContent` kullanılır. Masaüstü ilerleme rengini Material 3 üçüncül rollerinden alır; hata rengiyle karışmaz. İlerleme hesapları belge içeriğini biçimlendirmez veya değiştirmez.

### Klavye ile blok seçimi

Blok seçimi, metin imlecinden ayrıdır. Etkin blok, yalnız belge klavyeyi tutarken `actionPrimary` renginde ince bir odak çizgisi alır. Metin seçimi rengini değiştirmez ve başka bir denetime odaklanınca çizgi kaybolur.

### Yerel yorumlar

Yerel yorum, ajan notundan ayrı bir işlemdir. Metinde seçim araçlarından, Kanban’da karttaki yorum simgesinden, akışta ise adım notu kartından açılır. Metin bloğunun, Kanban kartının ve akış adımının yanında açık yorum sayısı `ViewCommentButton` ile görünür; düğme yalnız o hedefin yorumlarını açar. Yorum penceresi `RaisedCard` yüzeyini ve `MenuRow` satırlarını kullanır; hedefi kayıp yorumlar genel listede kalır ve gezinme düğmeleri kapanır. Yerel yorumdaki içerik ajana gitmez.

## Do's and Don'ts

- Bir yüzeyde birden çok `key` düğmesi kullanma.
- Düzenleme araçlarına ve menü satırlarına odak verme; imleç belgede kalır.
- Enter tuşunu iş silen seçeneğe bağlama.
- Görünür metni İngilizce yaz ve `qsTr()` içine al. Çevrilen metin listesini `Repeater` modeli yapma; model satır sayısı olsun, satır metnini sıra numarasıyla okusun. Yoksa dil değişince denetimler baştan kurulur.
