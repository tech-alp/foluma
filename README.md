# Foluma

Foluma, yapılandırılmış Markdown planlarını aynı belge oturumuna bağlı Odak ve Kanban görünümlerinde düzenleyen C++23 / Qt kütüphanesidir. Durum, not ve inceleme işareti tek belge geçmişini paylaşır; masaüstü uygulaması yerel dosya açma, güvenli kaydetme, yeniden açma ve dış değişiklik denetimini gösterir.

[Gömme kılavuzu](docs/embedding/README.md), Foluma’yı başka bir Qt uygulamasında kullanmayı anlatır.

## Derleme ve çalıştırma

Gerekenler: Cforgo 0.4.0, CMake 3.30+, Ninja ve masaüstü için Qt 6.12.1 SDK.
Ortak preset’ler Cforgo’nun Mac ve Linux kataloglarından türetilir. Cforgo,
`vcpkg.json` manifestini algılar; ayrı bir vcpkg toolchain tanımlanmaz.

İlk kurulumda `CMakeUserPresets.example.json` dosyasını
`CMakeUserPresets.json` olarak kopyalayıp yerel Qt yolunu doğrulayın.
Yerel dosya Git’e girmez. Gerekirse seçtiğiniz makine preset’inin `cacheVariables` bölümünde
`CMAKE_C_COMPILER` ve `CMAKE_CXX_COMPILER` ile derleyiciyi de belirtin. Ardından macOS’ta:

```sh
cmake --workflow --preset user-mac-dev
open build/user-mac-dev/apps/desktop/Foluma.app
```

Qt Creator’da da `user-mac-dev` preset’ini seçebilirsiniz. Uygulamaya plan
dosyası geçirmek için `Foluma.app/Contents/MacOS/Foluma <dosya.md>` çalıştırın.
Linux’taki karşılık `user-linux-dev`; Qt’siz çekirdek için
`cmake --workflow --preset core`. Qt yolu zaten ortamda tanımlıysa
`mac-dev`, `mac-release`, `linux-dev` ve `linux-release` doğrudan kullanılabilir.
Linux preset’leri mevcut ancak bu doğrulama macOS’ta yapıldı.

QWindowKit isteğe bağlıdır. Etkinleştirmek için yerel configure preset’ine
`FEATURE_QWINDOWKIT: true` ekleyin. macOS'ta tüm yerel araçlar ve Storyboard için
`cmake --workflow --preset user-mac-full` kullanılabilir (Qt yolu ortamda
tanımlıysa `mac-full`). Cforgo Sonnet ve QuaZip'i manifestten çözer; ayrı kurulum gerekmez.

[İsteğe bağlı yazım denetimi ve proje arşivi](docs/optional-tools.md), Sonnet ve QuaZip ile
Markdown dosyalarını değiştirmeden kullanılabilir. Qt yapılarında yerel dosya eki ve PDF, HTML, ODT, Markdown dışa aktarma da desteklenir.

## Kaynak ağacı

- `apps/desktop`: Qavsi Material 3 masaüstü uygulaması ve isteğe bağlı QWindowKit; QML ve denetleyiciler `apps/desktop/ui` altında.
- `libs/local-store`: Qt tabanlı yerel dosya açma ve kaydetme.
- `libs/editor`: Plandan bağımsız belge oturumu ve blok düzenleyici (`Foluma.Editor`).
- `plugins/plan`: Plan biçimi, modeli ve belge görünümü; görev verisinin tek sahibi.
- `plugins/flow`: Akış haritası biçimi, modeli ve belge içi görünümü (`Foluma.Flow`). Plan eklentisini bilmez.
- `plugins/question`: Soru kartı biçimi, modeli ve belge içi görünümü (`Foluma.Question`). Her belge türünde çalışır.
- `plugins/kanban`: Plan modelini kullanan Kanban görünümü (`Foluma.Kanban`).
- `plugins/plan-tabs`: Gömen uygulamalar için sekmeli `PlanView` (`Foluma.PlanTabs`).
- `libs/core`, `libs/markdown`: Qt’siz belge işlemleri.
- `libs/agent-bridge`, `tools/foluma`: yerel ajan bağlantısı ve bağımsız CLI.
- `tests/qt-host`: eski sade görüntüleyicinin entegrasyon testinde kullanılan ekranları; ikinci bir uygulama değil.

## Qraft sahne grafiği (isteğe bağlı)

`FOLUMA_BUILD_STORYBOARD=ON` ile Foluma, Markdown içindeki Qraft sahnelerini
QuickQanava grafiği, süre/geçiş denetimleri ve gerçek Qraft önizlemesiyle açar.
[Çalışan örnek ve kullanım](examples/qraft-storyboard/README.md).

## Biçimlendirme ve analiz

Cforgo sürümleri `.cforgo.json` içinde sabitlenir. Biçim ve analiz ayarları
Foluma deposunda tutulur; ayrı bir çalışma kopyasına veya Docker imajına ihtiyaç yoktur.
`.clang-format` C++23 projesi için `Standard: Latest` kullanır; `.clang-tidy`
Foluma'nın kendi `libs/` başlıklarını dışlamaz.

```sh
cfg tools install --no-input
cmake --workflow --preset user-mac-dev
cfg format --check --build build/user-mac-dev --require qml
cfg tidy --build build/user-mac-dev
```

`cfg format` C/C++, CMake ve QML biçimini kontrol eder; `--all` tüm Git-takipli
dosyaları seçer. `cfg tidy`, `cforgo-quality` preset'inin ürettiği
`compile_commands.json` dosyasını kullanır. `.qmllint.ini`, Qt SDK'nın
`qmllint` aracı içindir, `cfg tidy` bu denetimi çalıştırmaz. Özel QML modülleri
için masaüstü derlemesindeki import yollarını kullanın.

## Testler

Test hedefleri `tests/CMakeLists.txt` içinde, yalnızca `BUILD_TESTING` açıkken eklenir.
Qt/C++ ve Qt Quick etkileşim testleri Qt Test (QTest) kullanır.
Qt’den bağımsız çekirdek testleri Catch2 kullanır; Qt SDK gerektirmez.

```sh
cmake --workflow --preset core
cmake --workflow --preset user-mac-dev
```

Yalnızca belirli bir grubu tekrar çalıştırmak için:
`ctest --preset user-mac-dev -R '^foluma_desktop$' --output-on-failure`.

## Arayüz dili

Arayüzün kaynak metinleri İngilizcedir; her görünür metin `qsTr()` veya `tr()` içinden geçer.
Türkçe çeviri `translations/qml_tr.ts` içindedir, `qml_en.ts` yalnız İngilizce çoğulları tutar.
Metin ekledikten veya değiştirdikten sonra dosyaları güncelleyin, sonra boş kalan çevirileri yazın:

```sh
cmake --build --preset user-mac-dev --target update_translations
```

Dil, ayarlardaki `System / English / Türkçe` seçiminden gelir ve yeniden başlatmadan değişir.

## Bağımlılık yönetimi

Cforgo derleyici/triplet presetini ve vcpkg aracının bulunması veya edinilmesini sağlar. `vcpkg-configuration.json` ayrıca Foluma'nın resmi vcpkg git registry baseline'ını `9e593bb18ea69cc5095e012465dcd675a822ed0d` olarak sabitler. Cforgo mevcut `VCPKG_ROOT` değerini kullanabilir. Aracın sürümü ile registry baseline'ı ayrı kararlardır.

Qavsi Material 3, Qavsi Icons ve QtToastify commit’leri sabittir. QuickQanava da
Storyboard etkin olduğunda commit ve arşiv hash'iyle getirilir. Bu QML
bileşenleri aynı Qt SDK'yla kaynak olarak derlenir.

Qt 6.12.1 geliştiricinin kendi SDK'sından, `Qt6_ROOT` ortam değişkeniyle gelir;
vcpkg ikinci bir Qt kurmaz. `ports/` altındaki Qt kullanan paketlerin
tarifleri Cforgo yapılandırmasında build dizinine aktarılır. Qt
Core/Gui/Quick kütüphaneleri ve sürüm dosyasının SHA-256 özeti bu tariflerin
vcpkg ABI anahtarına eklenir. Qt kiti değiştiğinde eski kitin paketi yeniden
kullanılmaz. Qt SDK'sını değiştirirken temiz bir build dizini kullanın.
Cforgo'nun toolchain'i ve oluşturduğu triplet değişmez. İlk
yapılandırma ağ erişimi gerektirebilir.

Vcpkg manifesti cmark-gfm 0.29.0.13, nlohmann-json 3.12.0#2, json-schema-validator
2.4.0 ve testler için Catch2 3.15.3 sürümlerini sabitler. İsteğe bağlı özel
overlay'ler KSyntaxHighlighting/ECM 6.33.0, QWindowKit 1.5.0, Sonnet 6.33.0 ve
QuaZip 1.7.2'dir. Sonnet ve QuaZip paylaşımlı kalır; diğer Qt'ye bağlı
overlay'ler statik derlenir. Zlib sürümü registry baseline'ından çözülür.
Cforgo'nun `FEATURE_SPELLING` ve `FEATURE_PROJECT_ARCHIVE` seçenekleri
paketleri ve ilgili Foluma hedeflerini birlikte açar. Qt'siz `core` preset'i
bu paketleri istemez. İndirme ve ikili paket önbelleklerini vcpkg yönetir.

## Belge biçimi ve kullanım

Tek bir üst düzey `foluma` kod çiti JSON metadata taşır. Görevler, hemen altındaki `<!-- foluma-task:ID -->` işaretiyle tanınan üst düzey `##` başlıklarıdır. Görev adı ve açıklaması Markdown'dan, durum/not/inceleme metadata'dan gelir. Görsel sıra Markdown sırasıdır. [Örnek plan](tests/fixtures/release-plan.md) ve [JSON şeması](plugins/plan/schemas/plan-v1.schema.json) biçimi gösterir.

Odak görünümünde durum seçilir, inceleme işareti değiştirilir ve not yazılır. Notu uygula bir belge komutu oluşturur; Kaydet bekleyen notları tek işlemde uygular. Görünüm/görev değiştirmek not taslağını korur. Taslak varken belge Geri al/Yinele devre dışıdır; metin alanının kendi geri alması ayrıdır. Kanban kartının başlığı Odak görünümünü açar; durum seçimi kartı ilgili sütuna taşır. Kartın `⋮⋮` tutamacını başka bir sütuna sürüklemek de aynı durum komutunu tek kez uygular; önizleme ve hedef çerçevesi bırakma yerini gösterir. Esc veya sütun dışına bırakma iptal eder, aynı sütuna bırakma değişiklik oluşturmaz. Geri al/yinele ve kaydetme mevcut belge akışını kullanır. Klavye için durum seçicisi kullanılabilir.

Açıklama önizlemesi salt okunur Markdown'dır; kaynak sekmesi Markdown işaretlerini ve `foluma`/`json` kod bloklarındaki JSON anahtar/değerlerini renklendirir. Diğer kod dilleri çalıştırılmaz ve dil özelinde renklendirilmez. Renklendirme doğrulayıcı değildir; kaynak ve metadata sözleşmesi değişmez. Liste ve alıntı içindeki kod sınırları aynı cmark ayrıştırıcısından gelir.

Belge odaktayken macOS’ta ⌘⌥↑/↓, diğer sistemlerde Ctrl+Alt+↑/↓ blok seçimine geçer. ↑/↓ metin, görsel ve eklenti blokları arasında dolaşır; Enter seçili bloktaki metni veya ilk erişilebilen denetimi açar. Kopyala seçili bloğun kaynağını alır. Markdown belgelerinde Option/Alt+↑/↓ bloğu taşır, Escape blok seçimini bırakır. Aynı taşıma komutları komut paletinde de vardır ve belge geçmişinde tek bir geri alma adımıdır.

Görev listesinde ok tuşları seçim yapar; `▶` ve kalın yazı seçimi, ayrı çerçeve klavye odağını gösterir. Durumlar renk yanında `○ Açık`, `◐ Yapılıyor`, `✓ Tamamlandı` metniyle gösterilir. Tab ile uzun açıklamadan nota geçiş ve kaynakta klavye gezinmesi imleci görünür alana taşır.

Bağlantı tıklaması host'a istek iletir. Örnek host yalnız geçerli HTTP(S) adreslerini bir onay penceresinde gösterir; tarayıcı ancak **Tarayıcıda aç** seçilince açılır. Görsel, HTML, dosya URL'si veya betik üzerinden kaynak yüklenmez. [Sunum örneği](tests/fixtures/presentation-plan.md) zengin açıklamaları içerir.

Geçersiz, desteklenmeyen veya Foluma bloğu içermeyen Markdown kaynak görünümünde salt okunur kalır. Kaynak limiti 2 MiB, görev limiti 1.000 ve not limiti görev başına 64 KiB UTF-8'dir. Düzenleme yalnız metadata gövdesini yeniden üretir; çevresindeki Markdown baytları korunur.

## Mevcut sınırlar

- Açıklamalarda CommonMark başlık, paragraf, liste, alıntı, kalın/italik, satır içi ve fenced kod ile bağlantı metni gösterilir. Ham HTML ve kod metin olarak kalır; görseller yüklenmez. GFM tablo/görev listesi uzantıları, matematik ve Mermaid çizimi yoktur. Başlıklar ve kullanıcı notları düz metindir.
- Kanban sütunlar arası durum taşımasını destekler; sütun içinde yeniden sıralama yoktur ve Markdown görev sırası korunur. Görev eklenir, silinir; başlığı ve açıklaması kartta düzenlenir. Dar sayfada sütunlar alt alta gruplar olur.
- Core Qt'den bağımsızdır. Public API header/source biçimindedir. `tests/toolchain` yalnız C++23 named-module exporter/importer kanıtıdır; dağıtılabilir module SDK değildir.
- Oturum ve Qt modeli tek iş parçacığında kullanılır. Geçmiş oturum ömrü boyunca tutulur; geçmiş için bellek sınırı henüz yoktur. Yeniden açmada geçmiş sıfırlanır.
- Host kaydetmeden önce tam içerik hash'ini karşılaştırır, ardından QSaveFile ile atomik değiştirir. Son hash kontrolüyle yazma arasında kalan yarış için işletim sistemleri arası CAS garantisi verilmez. Farklı kaydet mevcut dosyanın üzerine yazmaz.
- Masaüstü görünümü Qavsi Material 3 ve Qavsi Icons kullanır. Ortak `Foluma.Plan` ve sade örnek tema paketine bağımlı değildir.
- AI, Runmark/OLY host adaptörleri, kurulu SDK/export paketi ve dağıtım hazırlığı kapsam dışıdır. Foluma Apache-2.0 lisanslıdır; ikili dağıtım öncesinde bağımlılık bildirimleri ve Qt koşulları ayrıca ele alınmalıdır.


### Connect an existing agent session

Open a Markdown plan in Foluma. In **Conversation**, click **Copy agent setup**
and paste the instructions into an existing local agent session (for example,
Codex or Claude Code). When it starts polling, the panel shows **Agent ready**.
Foluma does not launch or sign in to an agent. Open more Markdown files from
the **Plans** sidebar to keep them in one window. Not-yet-saved document edits,
conversation history, and agent connections stay with their own plan while you
switch. Reloading a plan resets that plan's conversation; closing the window
ends all connections. No TCP port or daemon is required.

On macOS, a terminal agent can show its generated plan in the running desktop
app with `open -a /absolute/path/to/Foluma.app /absolute/path/to/plan.md`.
Run **Copy agent setup** for the plan you want that agent to review.

For a local installation, build first, then run
`cmake --install <build-dir> --prefix "$HOME/.local"`. Put `$HOME/.local/bin` on PATH.
**Copy agent setup** uses the installed CLI when it is on the desktop application's PATH.
A developer build falls back to its sibling CLI; removing that build removes the fallback.
The desktop's `--agent-bridge` flag remains available for automation.

Agent skills live in `skills/`. `foluma skills link` links them into `~/.claude/skills` and
`~/.agents/skills` for Codex (`--agent claude,codex`, `--dry-run`; `unlink` and `status` too).
For persistent links, run the installed CLI (for example, `"$HOME/.local/bin/foluma" skills link`).
It links to the installed skill folders, including their references. The build CLI instead links to
the build tree for development. A folder or link pointing elsewhere is left untouched, including
links in the old Codex location `~/.codex/skills`.
`foluma check FILE.md` validates a plan the way the editor reads it.
1. Run `foluma poll SESSION` before sending. Foluma keeps drafts and queued notes if no agent is waiting.
2. Press **Send to Agent** to send the queued notes and optional draft in one request. Read the ordered `notes` array; each note has a `comment` and may include an `anchor` and the task’s current description (`before`).
3. For a chat reply, return the same `requestId` and a `message` string via `foluma reply SESSION`. For a proposal, return `edits`: one `{"blockId":"…","markdown":"…"}` per changed block, using the IDs and full Markdown in the request’s `blocks`. Foluma previews the complete package in Conversation. The older single-task `replacement` format still works. Do not edit the file yourself.
4. Poll again for the next request. One Accept applies the entire package as one undoable edit; Save writes it to disk. Reject changes neither. Edits to the plan invalidate outstanding requests.

Local comments stay on this device. New comments made while a document is unsaved are kept with the draft until Save. If Markdown saves but comments do not, Foluma keeps the comments pending and asks before closing.

Paste a copied bitmap into a saved document with ⌘V on macOS or Ctrl+V on Windows/Linux. Foluma saves a PNG under `images/` next to the Markdown file; text paste is unchanged.

See the [editor gallery](examples/editor-gallery/README.md) for Markdown, Kanban and Plan Map samples. The editor previews GFM tables and highlights fenced code with KDE Syntax Highlighting. Click a table cell to write in it, click a column head to align the column, or a code block to edit its Markdown.

## Lisans / License

Foluma'nın özgün kaynak kodu ve belgeleri [Apache License 2.0](LICENSE)
ile lisanslanmıştır. Üçüncü taraf kaynaklar ve bağımlılıklar kendi lisans
koşullarını korur; ayrıntılar için [üçüncü taraf bildirimlerine](THIRD_PARTY_NOTICES.md) bakın.

Foluma's original source code and documentation are licensed under
[Apache License 2.0](LICENSE). Third-party materials remain under their
own licenses; see [Third-party notices](THIRD_PARTY_NOTICES.md).
