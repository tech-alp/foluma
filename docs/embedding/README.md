# Foluma'yı host uygulamaya gömme

Foluma v0.1 kaynak hedefleriyle tüketilir. Host aynı Cforgo/vcpkg manifest çözümlemesini ve uyumlu Qt kitini sağlar. Hazır `find_package(Foluma)` kurulum paketi veya kararlı binary ABI henüz yoktur.

## Hedefler

| CMake hedefi | Sorumluluk | Qt |
|---|---|---|
| `Foluma::Core` / `foluma_core` | Session, revision, transaction, undo/redo | Gerektirmez |
| `Foluma::Markdown` / `foluma_markdown` | AST ve kaynak aralıkları, plugin registry | Gerektirmez |
| `Foluma::MarkdownRender` / `foluma_markdown_render` | Güvenli Markdown sunum izdüşümü, link hedefleri | Gerektirmez |
| `foluma_text_quick` / `foluma_text_quickplugin` | Bağımsız `Foluma.Text` önizleme ve kaynak renklendirme modülü | Qml/Quick |
| `foluma_editor_quick` / `foluma_editor_quickplugin` | DocumentSession, blok düzenleyici, `Foluma.Editor` QML modülü; eklentilere bağlı değil | Qml/Quick |
| `Foluma::Plan` / `foluma_plan` | v1 şema/domain doğrulaması, Plan komutları | Gerektirmez |
| `foluma_plan_quick` | PlanListModel, `Foluma.Plan` QML modülü | Qml/Quick |
| `foluma_plan_quickplugin` | Statik QML plugin kaydı | Qml/Quick |
| `foluma_kanban_quick` / `foluma_kanban_quickplugin` | `Foluma.Kanban` görünüm eklentisi; plan modelini kullanır, plan onu bilmez | Qml/Quick |
| `foluma_plan_tabs` / `foluma_plan_tabsplugin` | Sekmeli `PlanView`, `Foluma.PlanTabs` QML modülü | Qml/Quick |
| `foluma_local_store` | Örnek host'un yerel dosya adaptörü | Core |

Host CMake dosyasında C++23 seçin, gerekirse `BUILD_TESTING=OFF` ve `FOLUMA_BUILD_QUICK=ON` değerlerini `add_subdirectory(path/to/fomula)` öncesinde ayarlayın. Headless kullanımda Quick kapalı kalır. `PlanView` tüketicisi `foluma_plan_tabs` ve `foluma_plan_tabsplugin` hedeflerini linklemelidir. Kaynak içi `add_subdirectory` kullanımında örnek host da oluşturulur; örneği ayrı kapatan bir seçenek henüz yoktur. Host'un manifesti Foluma'nın bağımlılıklarını da içermelidir; alt projenin manifesti host manifestini otomatik birleştirmez.

## Oturum

```cpp
#include <foluma/plan.hpp>
#include <foluma/session.hpp>

auto session = std::make_shared<foluma::Session>(foluma::planCodec(), sourceUtf8);
if (!session->editable()) {
    // session->state().source ve diagnostic() host'un kaynak görünümünde gösterilir.
}
const auto revision = session->revision();
const auto documentId = session->state().documentId;
auto result = session->execute({
    {documentId, "task-a", "status", std::string("doing")},
    {documentId, "task-a", "note", std::string("Kontrol edildi")}
}, revision);
if (!result) {
    // result.error; tüm işlem reddedilir, kaynak/history/revision değişmez.
}
```

Aynı çağrının edit dizisi tek transaction ve tek undo adımıdır. Bir `Edit`; belge ID'si, hedef ID (`block.` komutlarında blok, plan komutlarında görev), operasyon, değer ve gerekirse ikinci operand (`argument`) taşır. Her komut aynı yoldan geçer: kaynak yazılır, bir kez ayrıştırılır, sonra denetlenir. Planı bozan veya komutun adını vermediği bir görünümü gizleyen değişiklik reddedilir. Operasyonlar `status`/`note` için UTF-8 string, `reviewed` için bool kabul eder. Belge ve görev ID'leri kaynaktan alınmalıdır. Her komut güncel beklenen revision ister; stale revision, hatalı ID/değer/operasyon reddedilir. Aynı değeri yazmak no-op'tur. Başarılı edit, undo ve redo revision'ı artırır. `undo(session->revision())` ve `redo(session->revision())` aynı oturum geçmişini kullanır.

Core dosya, ağ, Qt veya AI sağlayıcısı bilmez. `Codec` soyutlaması parse/apply sınırıdır; `Model` değişmez domain payload'ıdır. `planCodec()` Markdown registry'ye PlanPlugin kaydeder. Özel bir plugin, `foluma::Plugin` API sürüm 1 sözleşmesini uygular; `Registry::add()` yinelenen tür veya desteklenmeyen API sürümünü reddeder. Binary plugin yükleme protokolü sunulmaz.

## Qt Quick

```cpp
#include <plan_model.hpp>
#include <QQmlApplicationEngine>

auto model = std::make_unique<foluma::quick::PlanListModel>(session);
QQmlApplicationEngine engine;
engine.setInitialProperties({{"sourceModel", QVariant::fromValue(model.get())}});
engine.loadFromModule("Foluma.PlanTabs", "PlanView");
```

`PlanView` bir Item/ColumnLayout'tur; host onu kendi penceresine/layout'una yerleştirir. Örnek C++ yalnız modül oluşturma sınırını gösterir. Model, engine ve bağlı QML nesneleri var olduğu sürece yaşamalıdır; yukarıdaki değişken sırası engine'in modelden önce yok edilmesini sağlar. QML içinde `import Foluma.PlanTabs` ve `PlanView { sourceModel: host.planModel }` kullanılabilir.

Aynı `shared_ptr<Session>` ile birden fazla model/view oluşturulabilir. Rollerin adları `taskId`, `title`, `description`, `status`, `note`, `reviewed`'dır. `todo`, `doing`, `done` proxy'leri kaynak sırasını korur. Model `errorOccurred` sinyalini host'a iletin. `source`, `diagnostic`, `dirty`, `revision`, `canUndo`, `canRedo` ve `hasDrafts` UI durumunu taşır.

Kanban tutamacı her iki sunumda aynı `KanbanMove` denetleyicisini kullanır. Başlangıçta model kimliği, görev ID ve tam `qulonglong` revision yakalanır. Geçerli sütunlar arası bırakma, pointer/drop bildirimi tamamlandıktan sonra mevcut `setStatus(id, status, expectedRevision)` çağrısını tek kez kuyruğa alır. Kalıcı kart konumu yalnız modelden gelir; Markdown sırası ve şema değişmez. Salt okunur/geçersiz belge, yabancı kaynak, sütun dışı hedef, Esc, eski revision veya değişmiş/yok edilmiş model komut üretmez. Aynı sütuna bırakma no-op'tur. Tutma sırasında görünümü gizlemek iptal eder; kabul edilmiş bırakma, aynı model/revision geçerliyse sekme değişiminden sonra uygulanır. Görünümün yok edilmesi bekleyen komutu da iptal eder. Durum ComboBox'ı klavye alternatifi olarak kalır.

Not taslakları Qt modeline aittir. Aynı Session'ı kullanan **ayrı modellerin taslakları paylaşılmaz**; iki görünümün aynı taslağı görmesi için aynı PlanListModel'i verin. `applyNote(id, revision)` tek notu, `applyAllNotes()` modeldeki tüm notları tek transaction ile uygular. Host kaydetmeden önce bu çağrının başarısını kontrol eder. `dirty()` yalnız uygulanmış belge değişiklikleridir; kapanış/yeniden yükleme kararında `dirty || hasDrafts` kullanın. Taslaklar varken model belge undo/redo komutunu reddeder.

Session ve modeller tek iş parçacığı içindir. `subscribe()` gözlemcilerinden komut çalıştırmayın; komutu olay döngüsüne kuyruğa alın. Subscription'ı tüketici yok olmadan kaldırın. Callback istisnası commit edilmiş değişikliği geri alamaz ve dışarı taşınmaz. Async kayıtta snapshot'u oturumun iş parçacığında alın, I/O sonucunu aynı iş parçacığına taşıyın.

## Host kaydetme sözleşmesi

1. Açılışta dosya içeriğini ve bir sürüm/hash token'ını okuyun. Okunan baytlarla Session oluşturun.
2. Kaydetmeden önce not taslaklarını uygulayın; başarısızsa kaydı durdurun.
3. `const auto snapshot = session->snapshot();` ile source/revision kopyası alın.
4. Host, açılış/son kayıttaki token ile diskin tamamını karşılaştırır. Eşleşmiyorsa disk ve bellek içeriğini koruyup hata gösterir.
5. Atomik yazma başarılı olduğunda `session->markSaved(snapshot)` çağırın. Başarısız kayıtta çağırmayın. Kayıt sürerken oluşan daha yeni editler böylece dirty kalır.

`libs/local-store/local_store.*` bunun SHA256 + QSaveFile örneğidir. Direct-write fallback kapalıdır; aynı içerik tekrar yazılmaz. Boş token yeni dosya oluşturma anlamındadır, mevcut dosyayı ezmez. Dış değişiklikte kullanıcı yeniden yükleyerek kendi editlerini bırakmayı veya yeni konuma kaydetmeyi seçer. Kapanış/açılış/yeniden yükleme için Save/Discard/Cancel akışını host yönetir. History ve revision disk formatına yazılmaz.

## Belge görünümü ve görünüm eklentileri

`PlanDocumentView`, belgeyi bloklar halinde gösterir. Gömülü görünümleri host, her DocumentView için listeler; her görünüm `ViewBlock` türünden bir nesnedir (`documentType`, `type`, `title`, `view`). Plan görünümleri `PlanViewBlock` kullanır.

```qml
import Foluma.Plan
import Foluma.Kanban

PlanDocumentView {
    id: page
    sourceModel: host.planModel
    views: [
        KanbanBlock { host: page },
        PlanMapBlock { host: page }
    ]
}
```

`type`, belge biçiminin tanıdığı bir tür olmalıdır (`Plugin::viewBlocks`). Listelenmeyen görünümün bloğu metin olarak kalır; belge yine açılır ve düzenlenir.

Renkler, yazı tipleri ve köşe tek yerden gelir: host `DocumentView.viewTheme` nesnesini (`Foluma.Editor` içindeki `ViewTheme`) bir kez doldurur. Belge ve bütün görünümler bu nesneyi okur. Yeni bir görünüm `host.viewTheme` kullanır; kendi rengini yazmaz ve ayrı palet türü tanımlamaz. `desktop_tests` bunu denetler.

Görünüm düğmesi `ViewButton`'dır ve yalnız rol alır (`Primary`, `Normal`, `Quiet`); `theme` olarak `ViewTheme` verilir. StyleKit stili kullanan host, her rolün variation adlarını `ViewTheme.buttonPrimary`, `buttonNormal` ve `buttonQuiet` içine yazar. Yazmazsa düğme `ViewTheme` renkleriyle çizilir. `ViewButton`, `Qt.labs.StyleKit` modülünü (Qt Labs, uyumluluk sözü yok) çalışma zamanında ister.

## Markdown içinde özel, düzenlenebilir blok

Editör, özel blok eklemek için Plan veya masaüstü uygulamasına ihtiyaç duymaz. Host iki şeyi kaydeder:

1. **C++ / belge:** Aynı Registry içinde çit adını ve içeriğin geçerli olup olmadığını belirleyen küçük bir doğrulayıcıyı kaydet.
2. **QML / görünüm:** DocumentView.views listesine aynı type değerini kullanan bir ViewBlock ekle.

```cpp
// milestoneBlock(): {"foluma-milestone", payloadValidator}
foluma::Registry registry;
registry.add(foluma::milestone::milestoneBlock());
auto codec = std::make_shared<foluma::MarkdownCodec>(std::move(registry));
auto session = std::make_shared<foluma::Session>(codec, markdownBytes);
foluma::quick::DocumentSession document(session);
```

```qml
import Foluma.Editor
import Foluma.Milestone

DocumentView {
    session: host.document
    views: [MilestoneBlock {}]
}
```

MilestoneBlock ve doğrulayıcısı [yeniden kullanılabilir Foluma.Milestone QML modülündedir](../../plugins/milestone). Masaüstü ve örnek host aynı modülü kullanır.
Yeni bir tür eklerken Foluma.Editor veya Plan kaynak kodunu değiştirmeye gerek yoktur.

```markdown
~~~foluma-milestone
pending
Ödeme akışını doğrula
~~~
```

Düğmeye basıldığında BlockExtensionView.replaceText(text, expectedRevision) mevcut belge oturumuna bir komut yollar.
Yalnızca iki çit arasındaki içerik değişir. Aynı Session'a bağlı diğer görünümler güncellenir; Ctrl+Z/Cmd+Z belge komutunu geri alır.
Başka bir düzenleme revizyonu değiştirdiyse, doğrulayıcı içeriği reddederse veya yeni metin çitin dışına taşıyorsa komut uygulanmaz.

**Sınır:** İlk API, ilk sütunda başlayan, açıkça kapanan üst düzey foluma-* çitleri içindir. Geçersiz, kayıtlı olmayan,
iç içe veya QML görünümü bağlanmamış bir blok normal Markdown kodu olarak kalır. Dosyadan QML ya da başka kod çalıştırılmaz;
bileşenleri uygulama seçer. Belgenin asıl kaynağı düz Markdown, düzenleme geçmişi aynı Session'dır.
AFFiNE'in [BlockSuite yaklaşımından](https://blocksuite.io/guide/component-types) alınan fikir, blok doğrulama ve görünümün
editör dışında kaydedilmesidir. Yjs, yeni bir blok deposu, kalıcı blok kimliği veya graph bu pilotun parçası değildir.

## Native blok belgeleri (isteğe bağlı)

Markdown varsayılan ve değişmeyen formattır. Plan/BD verisi Markdown yolunda aynı eklentilerce yönetilir.
Zengin blok içeriği için host, yeni bir belgeyi açıkça JsonBlockCodec ile açabilir (örneğin example.foluma.json).
Masaüstünde **Open document → Native blocks (*.foluma.json)** ile açılır, veya New from template → Native milestone document seçilir. Save As aynı uzantıyı kullanır; Markdown belgesi JSON’a kendiliğinden dönüştürülmez. Native format için yalnız açık opt-in yapan ViewBlock (supportsNativeBlocks: true) kullanılır. Tanınmayan tipler korunmuş JSON kaynağı olarak gösterilir.

Bu formatta C++ BlockDocument, kalıcı id'leri olan sıralı BlockNode nesnelerini ve JSON türleriyle
saklanan properties alanlarını tutar. Markdown'dan farklı olarak konum veya içerik değişimi id'yi değiştirmez.

```json
{
  "format": "foluma.blocks",
  "version": 1,
  "id": "production",
  "blocks": [
    {"id": "payment-check", "type": "foluma-milestone",
     "properties": {"title": "Verify payment", "done": false}}
  ]
}
```

İki format da aynı Session, DocumentSession, DocumentBlocks, DocumentView, değişiklik kontrolü ve
undo/redo'yu kullanır. Native model değişmez bir snapshot'tır: codec bir adayı düzenler, doğrular, ardından
Session yeni durumu atomik olarak yayınlar. JSON baytları kayıt ve geçmiş için üretilmiş bir snapshot'tır,
ikinci düzenlenebilir bir depo değildir. Değişiklik yoksa dosya ilk baytlarıyla aynen korunur; değişiklikten sonra
sürümlü standart JSON üretilir. Tam sayılar signed/unsigned 64 bit olarak korunur, ondalık sayılar
sonlu IEEE-754 binary64 tipindedir (büyüklük 2^63'ten küçük). Keyfi hassasiyet için string tercih edilir.
Bilinmeyen tür ve alanların desteklenen JSON değerleri diğer alanlarla beraber saklanır;
örneğin Qraft sahne ayarları ve özel eklenti verileri metin içine gömülmek zorunda değildir.

```cpp
auto codec = std::make_shared<foluma::JsonBlockCodec>(foluma::milestone::milestoneValidators());
auto session = std::make_shared<foluma::Session>(codec, fileBytes);
foluma::quick::DocumentSession document(session);
```

'Foluma.Milestone' modülündeki aynı MilestoneBlock, Markdown için replaceText, native belge için
replaceProperty kullanır. Native görünüm properties snapshot'ını okur; tek alan değişirse diğer alanlar yazılmaz.

```qml
import Foluma.Editor
import Foluma.Milestone

DocumentView {
    session: host.document
    views: [MilestoneBlock {}]
}
```

**Kayıt backend'i:** Session, dosya sistemine bağımlı değildir. Host dosya/servis/bellek kaynağından
baytları verir; save için snapshot alır ve başarılı kayıt sonrası markSaved çağırır.
Mevcut LocalStore (SHA-256 içerik token'ı) her iki formatta aynıdır. Yeni dosya aynı dizindeki geçici
dosyanın atomik ve overwrite yapmayan rename işlemiyle oluşturulur. Var olan dosya QSaveFile ile atomik
olarak değiştirilir; token dış düzenlemeyi tespit eder, fakat bağımsız bir harici yazıcıya karşı token kontrolüyle
son rename arasındaki yarış penceresi mevcut sözleşmenin sınırıdır. Başarısız kayıt Session'ı temizlemez.

**V1 kapsamı:** Düz blok listesi, boyut ve derinlik sınırları, geçerli/birbirinden farklı id'ler ve sürüm kontrolü.
Kayıtlı türlerin özelliklerini host doğrulayıcıları denetler. Tanınmayan tipler salt okunur JSON görünümüne
düşer; yeni ve tanınmayan envelope alanları reddedilir. Yalnız property değişikliği ve undo/redo bu pilotta
native edit işlemleridir. Ağaç/children, blok ekleme/çıkarma/sıralama, kalıcı Markdown yorum anchor'ları,
genel masaüstü dosya açıcı, CLI/agent bridge ve tüm storyboard arayüzünün native formata aktarılması bu
pilotun kapsamı değildir. JSON formatı açılmak için açıkça seçilir; hiçbir mevcut Markdown dosyası dönüştürülmez.

## Sunum ve tema sınırı

`Foluma.Text`, Plan/Session/depolama bağımlılığı olmayan bir sunum modülüdür; mevcut cmark-gfm ve Qt Quick kullanır. Bağımsız tüketici `foluma_text_quick` ve `foluma_text_quickplugin` hedeflerini linkler. Qt gerektirmeyen tüketici `<foluma/render.hpp>` içindeki `renderMarkdown(std::string_view)` ile `html`, `linkTargets` ve `omittedImages` alır; dosya veya ağ erişimi yapılmaz.

```qml
import Foluma.Text as FolumaText

FolumaText.MarkdownView {
    markdown: host.description
    onLinkRequested: target => host.requestExternalLink(target)
}
```

`MarkdownView` salt okunur, seçilebilir zengin metin üretir; `font`, `color`, `codeBackground`, `linkColor`, `monospaceFamily`, `contentHeight` ve `contentWidth` sunar. İçeriği saran viewport genişliği belirlemelidir. `HighlightedSource { source: host.source; dark: host.dark }` aynı şekilde salt okunur düz kaynağı renklendirir. İki bileşenin `ensureVisibleRequested(rect area)` sinyali kendi koordinatlarındaki odak/imleç alanını taşır; viewport bunu kaydırarak görünür kılmalıdır. Her iki Plan görünümü bunu uygular. C++ `SourceHighlighter` doğrudan QTextDocument'e veya QML `textDocument` özelliğiyle QQuickTextDocument'e bağlanabilir.

Önizleme CommonMark başlık/paragraf/liste/alıntı/yatay çizgi, kalın/italik, satır içi/fenced kod ve bağlantı etiketlerini gösterir. Ham HTML kaçırılır ve görünür metin olur; görsel yerine alt metni ve yüklenmediği bilgisi verilir. Kaynaktan HTML, script veya kod çalıştırılmaz; görsel, stil veya dış kaynak indirilmez. GFM tabloları/görev listesi, matematik, Mermaid ve HTML render'ı eklenmedi. Sunum sınırı 2 MiB ve 128 AST derinliğidir; kaynak yine korunur.

Renderer dış adresleri `href` olarak üretmez; yalnız üretilmiş `foluma-link:N` token'ları kullanır. `MarkdownRenderer` token'ı mevcut kaynak hedefiyle çözer ve yalnız credentials içermeyen, host'u bulunan geçerli HTTP(S) için `linkRequested(url)` yayar. Bu bileşen URL açmaz. `PlanView` aynı sinyali host'a iletir. Host ek izin/hedef politikasını uygular; örnek `ViewerController` pending adresi gösterir, yalnız kullanıcı onayında QDesktopServices çağırır. İptal, görünüm/tema değişimi ve link isteği belge komutu oluşturmaz.

Kaynak renklendirme, kod bloğu aralıklarını revision başına cmark AST'den alır; liste/alıntı çitleri normal Markdown durumunu bozmaz. `foluma`/`json` içinde anahtar, string, sayı ve boolean/null ayrılır. JSON renklendirme sözcükseldir; şema doğrulamasının yerine geçmez. Diğer kodlar düz kod rengi taşır. Kaynak baytları, parser/domain/komut/undo/kayıt sözleşmesi sunumdan etkilenmez.

Başlıklar ve kullanıcı notları açık `PlainText` kalır. Temel görünüm başlık düğmelerine yerel Basic stil uygular; viewer global `QQuickStyle::setStyle()` çağırmaz.

Qavsi Material 3 yalnızca isteğe bağlı masaüstü görünümünde kullanılır. Gömülü tüketiciler `FOLUMA_BUILD_DESKTOP=OFF` ile `Foluma.Plan` ve `Foluma.Text` modüllerini Qavsi olmadan kullanabilir. Masaüstü hostu stili pencere kökünde uygular; Core ve Plan sözleşmeleri değişmez.
