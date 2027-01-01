# İsteğe bağlı yerel Foluma araçları

Yazım denetimi ile ZIP arşivi birbirinden bağımsızdır; normal derlemede ikisi de
kapalıdır. Var olan Markdown biçimi, belge oturumu ve kaydetme akışı değişmez.

## Derleme

Cforgo 0.4.0, mevcut Qt SDK'sını kullanarak bu iki bağımlılığı vcpkg
manifestinden kurar. `Qt6_ROOT` ortamda veya geliştirici preset'inde
tanımlanır; ayrı bir Qt, Sonnet ya da QuaZip kurmak gerekmez.

| Cforgo seçeneği | Sabit paket | Foluma API’si |
| --- | --- | --- |
| `FEATURE_SPELLING=ON` | `foluma-sonnet` 6.33.0 | `Foluma::Spelling`, `import Foluma.Spelling` |
| `FEATURE_PROJECT_ARCHIVE=ON` | `foluma-quazip` 1.7.2 | `Foluma::ProjectArchive` |

İkisi için de Qt görünümleri gerekir. macOS'ta ikisini, Storyboard'u ve
diğer isteğe bağlı yerel bileşenleri birlikte açmak için:

```sh
cmake --workflow --preset user-mac-full
```

Yalnızca bir aracı seçmek için `user-mac-dev` yerel configure preset'inde
ilgili `FEATURE_*` değerini `true` yapın, sonra aynı workflow'u kullanın.
Qt6_ROOT zaten ortamda tanımlıysa `mac-dev` veya `mac-full` da kullanılabilir.
Cforgo'nun ürettiği hedef triplet ve toolchain aynen kalır. Her Qt bağımlı
overlay'in paket ABI'si seçilen SDK'nın kütüphane ve sürüm dosyalarının
hash'ini içerir.

Sonnet ve QuaZip mevcut davranışı koruyarak paylaşımlı derlenir.
Sonnet'in macOS sağlayıcısı `NSSpellChecker`'dır. Foluma'nın yerel vcpkg
derlemesi kendi paketindeki `plugins/kf6/sonnet` eklentisini bulur; elle
`QT_PLUGIN_PATH` tanımlamak gerekmez. Yerel CLI kurulumu da aynı yapılandırılmış
vcpkg paket dizinini kullanır; bu build dizinini koruyun. Bir ikili dağıtım
yapılacaksa paylaşımlı
kütüphaneler, sözlük sağlayıcısı, Qt eklenti dizini ve lisansları ayrıca
paketlenmelidir. Linux/Windows sağlayıcı ve paket derlemeleri henüz doğrulanmadı.

Başka bir host'un önceden derlediği aynı Qt SDK uyumlu kütüphanelerle
Foluma'yı gömme yolu da korunur: bu durumda host bağımlılıkları kendisi
sağlar ve `FOLUMA_BUILD_SPELLING`, `FOLUMA_BUILD_PROJECT_ARCHIVE` CMake
seçeneklerini kullanır. Gerekirse sağlayıcı dizini Qt'nin
`QT_PLUGIN_PATH` listesine eklenir.

## Yazım denetimi

~~~sh
foluma spell languages
foluma spell tr "Ödeme Planı.md"
~~~

İlk komut bu makinenin sözlük kodlarını JSON olarak listeler. İkinci komut
Markdown’daki düz yazıyı denetler ve önerileri raporlar; sözlük yoksa açık bir
hata döndürür. Bir öneri dosyayı kendiliğinden değiştirmez. Kod çitleri, satır
içi kod, bağlantı hedefleri ve yaygın kod kimlikleri rapora girmez. Bir kontrol
en fazla 128 KiB Markdown tarar; kelime veya hata sayısı sınırına ulaşan rapor
`truncated` olarak işaretlenir.

Qt host’u `foluma_spellingplugin` hedefini bağlayıp, örneğin bir kullanıcı
düğmesiyle modeli doldurabilir. `markdown` özelliğine Foluma belge oturumunun
`source` değeri verilebilir:

~~~qml
import QtQuick
import QtQuick.Controls
import Foluma.Spelling

Column {
    id: root
    required property string markdown

    MarkdownSpellcheck { id: spelling }

    Button {
        text: qsTr("Check spelling")
        enabled: spelling.dictionaries.includes("tr")
        onClicked: spelling.check(root.markdown, "tr")
    }
    Label { text: spelling.error }
    Repeater {
        model: spelling
        delegate: Label {
            required property string word
            required property var suggestions
            text: word + ": " + suggestions.join(", ")
        }
    }
}
~~~

Masaüstünde belge menüsündeki **Yazım denetimi…** komutunu aç. Türkçe veya
İngilizce sözlüğünü seç, öneriyi ve bulunduğu metni incele. Uygula düğmesi yalnız
tam olarak eşleştirilebilen düz metin kelimeleri için kullanılır. Biçimlendirilmiş
ya da belirsiz konumlarda **Bloğu göster** ile elle düzenleyebilirsin. Her düzeltme
bir belge geri-alma adımıdır. Dosya otomatik kaydedilmez veya değiştirilmez.
Denetim yalnız pencere açıkken, belge değişikliği sonrası kısa gecikmeyle
yenilenir; satır içi alt çizgi eklemez. Eksik sözlük açıkça belirtilir.

## Proje arşivi

~~~sh
foluma archive pack ./proje "Ödeme Planı.md" ./paylasim.zip "assets/şema.png"
foluma archive unpack ./paylasim.zip ./kopya
~~~

ZIP, bir `.md` belgeyi ve yalnız komutta seçilen varlıkları proje köküne göre
göreli adlarıyla saklar. Komutlar JSON’da belgenin arşiv içi adını döndürür.
Saklanan Markdown ve varlık baytları değişmez. Varlıkları otomatik aramaz;
bağlantıları yeniden yazmaz veya çıkardığı dosyaları çalıştırmaz.

Yeni bir arşiv adı ya da yeni bir klasör gerekir; mevcut çıktıların üstüne
yazılmaz. Çıkarma yalnız normal dosyaları kabul eder. Üst dizine çıkan,
mutlak, bağlantı türündeki veya çakışan üyeler reddedilir. Sınırlar: 256 dosya,
dosya başına 64 MiB ve toplam 256 MiB açılmış veri. Çıktı tamamlanmadan hedef
adında görünmez. Başarısız bir işlem özgün dosyalara dokunmaz. ZIP, Foluma’nın
açık belge biçimi değil, dosyaları taşıma kabıdır.

Masaüstünde **Projeyi ZIP olarak paketle…** komutu yalnız kaydedilmiş,
değişmemiş Markdown belgesini ve dosya seçiciden açıkça seçtiğin proje
varlıklarını paketler. Kaynak dosya otomatik kaydedilmez. **Proje ZIP dosyasını
aç…** komutunda ZIP dosyasını, mevcut üst klasörü ve yeni klasörün adını
seçerek aynı doğrulanmış çıkarma SDK’sını kullanırsın. Mevcut dosya ya da klasör
üzerine yazılmaz; çıkarılan belge otomatik açılmaz. İki komut da QuaZip
desteği kapalıysa menüde görünmez.

## Kaynak ve lisans

[Scrite’ın](https://github.com/teriflix/scrite/blob/master/LICENSE.txt)
iş akışı referanstır; GPLv3 Scrite kaynak kodu projeye alınmamıştır.
Yerelde doğrulanan [Sonnet 6.33.0 çekirdeği ve macOS sağlayıcısı](https://github.com/KDE/sonnet/tree/v6.33.0/src)
LGPL-2.1-or-later; [QuaZip 1.7.2](https://github.com/stachenov/quazip/blob/v1.7.2/quazip/quazip.cpp)
LGPL-2.1-or-later ve altındaki Minizip kodu zlib ailesi lisanslıdır.
Dağıtıma kütüphane eklenirse ilgili lisans bildirimleri, sağlayıcı bağımlılıkları
ve dağıtım koşulları ayrıca ele alınmalıdır.

## Local attachments and PDF

These two tools are included in Qt builds (the Qt-free core is unchanged).
They use native Qt file and PDF facilities; no Scrite source or new library is needed.

- In a saved Markdown document, choose **Attach local file…** in the block
  menu or command palette. Select an existing file in the document's folder
  or a subfolder. Foluma creates a standard Markdown link with the optional
  title `foluma-attachment`, e.g. `[Notes](assets/notes.txt "foluma-attachment")`.
  Other Markdown readers still see a normal link; unmarked links retain their
  existing presentation. The attachment card shows the actual name, MIME type,
  size and relative path. **Show in folder** opens the containing folder on an
  explicit click; it does not execute the file. Files are not copied, fetched,
  moved or deleted by the card. Save As into another folder requires the same
  relative files to be present there. Removing/undoing the card never deletes files.
- **Export… → PDF** in the document menu exports the current committed Markdown
  (including unsaved document edits) as either the actual editor appearance or
  a selectable-text document. It does not save the Markdown or include private
  comment/conversation sidecars. See the rendering differences below.
- Attachment references reject unsafe, missing or linked paths, with the same
  portable path rules as the archive tool, and a 64 MiB file limit. PDF export
  requires a new local `.pdf` path and refuses existing files and symlinks.
  The text input limit is 2 MiB.

SDK: `Foluma::DocumentFiles` (`document_files.hpp`), and the CLI:

```sh
foluma attachment plan.md assets/notes.txt  # JSON with Markdown and file metadata; no write
foluma pdf plan.md plan-review.pdf          # prints the new PDF path
foluma archive pack . plan.md review.zip assets/notes.txt  # optional QuaZip tool
```

The archive remains opt-in and includes only the explicitly named assets.

## Document export formats

The Qt SDK provides one typed format catalog and writer through
`Foluma::DocumentFiles` (`document_export.hpp`). The desktop **Export…**
dialog reads that catalog and shows paper size and margin options only for PDF.
A document change while the dialog is open invalidates the selected snapshot.

- PDF: native Qt writer, A4 or US Letter, 8/16/24 mm page margins. Choose
  **Editor appearance** (desktop default) for actual visual pages, or
  **Selectable text** for Unicode text, tables, code and HTTP(S) links.
- HTML: choose the actual editor appearance as embedded raster pages (offline)
  or the selectable-text layout as a responsive static page. Both have a
  restrictive CSP; there are no scripts, external images or dependencies.
  HTTP(S) links in selectable-text mode require a reader click.
- ODT: native Qt OpenDocument writer when the current Qt kit supports it.
- Markdown: exact UTF-8 source snapshot, including interactive block source.

Editor appearance reuses the native QML editor delegates in a separate
software-rendered process. It retains the captured editor width, theme,
font settings, tables, code cards, Kanban and safely referenced local images,
while excluding interactive controls and application chrome. Ordinary content
keeps its original block geometry; oversized blocks are divided into continuous
raster slices across pages. Interactive blocks without a supported static view
(e.g. Plan Map, Flow, Storyboard) show labeled source; arbitrary storyboard QML
and remote link previews are not executed. Appearance mode limits: 320–1800
logical-pixel editor width, 300 blocks, 100 pages, 2 MiB Markdown and 128 MiB
output. It uses 2× native screenshots, so PDF/HTML text cannot be selected,
searched or read as semantic content; select the text layout for those needs.
The CLI continues to use selectable-text/static formats. Those formats include
a visible note explaining that interactive blocks are shown as source, images
as alt text, and files are not embedded. Export never
writes the original, saves its dirty state, or replaces an existing destination.
The project-package command continues to require an explicit saved document and
a list of assets; it is intentionally separate from snapshot export.

```sh
foluma export formats
foluma export pdf plan.md review.pdf --paper letter --margins 16
foluma export html plan.md review.html
foluma export odt plan.md review.odt
foluma export markdown plan.md review.md
# Existing PDF interface still works:
foluma pdf plan.md review.pdf
```
