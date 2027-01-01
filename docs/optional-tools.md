# İsteğe bağlı yerel Foluma araçları

Yazım denetimi ile ZIP arşivi birbirinden bağımsızdır; normal derlemede ikisi de
kapalıdır. Var olan Markdown biçimi, belge oturumu ve kaydetme akışı değişmez.

## Derleme

Aynı Qt 6 SDK’sıyla derlenmiş **paylaşımlı** bağımlılıkları geliştirici
preset’inin `CMAKE_PREFIX_PATH` listesine ekleyin. Bir aracı açmak ötekini
gerektirmez; ikisi için de `FOLUMA_BUILD_QUICK=ON` gerekir:

| CMake seçeneği | Bağımlılık | Foluma API’si |
| --- | --- | --- |
| `FOLUMA_BUILD_SPELLING=ON` | `KF6Sonnet` 6.33+, bir sözlük sağlayıcısı | `Foluma::Spelling`, `import Foluma.Spelling` |
| `FOLUMA_BUILD_PROJECT_ARCHIVE=ON` | `QuaZip-Qt6` 1.7.2+ | `Foluma::ProjectArchive` |

Cforgo/vcpkg, Foluma’nın mevcut paketlerini aynı şekilde sağlar. Bu iki isteğe
bağlı bağımlılık otomatik indirilmez veya Foluma’ya gömülmez. Sonnet’in
Qt eklentileri ayrı bir prefix’teyse o prefix’in eklenti dizinini
`QT_PLUGIN_PATH` listesine ekleyin (içinde `kf6/sonnet` olan dizin).
Örneğin, Sonnet’in macOS’ta `NSSpellChecker` eklentisi kullanılabilir.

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

Bu manuel, salt okunur bir denetimdir. Masaüstü editöründe otomatik alt çizgi,
yazarken denetim veya otomatik değiştirme eklemez.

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

## Kaynak ve lisans

[Scrite’ın](https://github.com/teriflix/scrite/blob/master/LICENSE.txt)
iş akışı referanstır; GPLv3 Scrite kaynak kodu projeye alınmamıştır.
Yerelde doğrulanan [Sonnet 6.33.0 çekirdeği ve macOS sağlayıcısı](https://github.com/KDE/sonnet/tree/v6.33.0/src)
LGPL-2.1-or-later; [QuaZip 1.7.2](https://github.com/stachenov/quazip/blob/v1.7.2/quazip/quazip.cpp)
LGPL-2.1-or-later ve altındaki Minizip kodu zlib ailesi lisanslıdır.
Dağıtıma kütüphane eklenirse ilgili lisans bildirimleri, sağlayıcı bağımlılıkları
ve dağıtım koşulları ayrıca ele alınmalıdır.
