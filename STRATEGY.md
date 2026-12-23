# foluma Strategy

## Vision

<!-- vision: author-approved 2026-12-23 -->

`foluma`, ajanla tartışılan teknik bir konunun okunan, görülen ve elle değiştirilen bir belgeye dönüşmesi için vardır.
Bir planı ya da mimariyi önce anlamak, sonra değiştirmek isteyen geliştiriciye hizmet eder.
Ajanın anlattığını okunaklı yazıya, dokunulabilir haritaya ve adım adım izlenen akışa çevirir.
Tek bir şeyin sahibidir: kullanıcı ile ajanın teknik bir konuyu birlikte çözdüğü yerel çalışma alanı.

### Belge tek kaynaktır

Belge düz Markdown dosyasıdır ve Foluma olmadan da okunur.
Harita, pano ve akış aynı belgenin görünümleridir.
Bir görünüm belgedeki veriyi kopyalamaz, onu okur ve ona yazar.
Görünümde yapılan her içerik değişikliği belgede tek bir komuttur ve tek adımda geri alınır.
Elle dizilen harita konumları da belgede saklanır, çünkü dizilim anlatımın parçasıdır.
Belgeyi bozan değişiklik reddedilir, yarım uygulanmaz.
Foluma'nın tanımadığı içerik silinmez, olduğu gibi kalır.
Mermaid kod bloğu harita olarak görünür, çünkü ortak dil Foluma dışında da okunur.
Mermaid'in ifade edemediği girdi, çıktı ve adımlar Foluma'nın kendi harita türüyle yazılır.

### Anlatım elle tutulur

Harita bir resim değildir: kullanıcı bir parçayı seçer, sürükler, bağlar ve düzeltir.
Kullanıcı anlamadığı parçayı haritada gösterir ve soruyu tam o parça üzerinden sorar.
Akış haritası her adımın ne aldığını, ne ürettiğini ve sonraki adıma ne verdiğini gösterir.
Akış örnek veriyle oynar.
Bir adım ancak kullanıcı o adıma izin verince gerçekten çalışır.
Animasyon yalnız sırayı, veri geçişini ya da durum değişimini anlatır.
Hazır harita türü yetmediğinde ajan konuya özel çizim kodu yazar ve Foluma onu kapalı bir alanda çalıştırır.
Süs için hareket eklenmez ve hareketi azaltma ayarına uyulur.

### Canlı tartışmada birlikte yazılır, dışında ajan önerir

Canlı tartışma dışında ajanın değişikliği, kullanıcı kabul edene kadar belgeye yazılmaz.
Canlı tartışmayı her belge için kullanıcı açar ve kapatır, açık olduğu ekranda görünür.
Canlı tartışmada ajan haritayı ve metni birlikte, onay beklemeden değiştirir.
Her kutuda durmak konuşmayı keser, metnin geride kalması da haritayla çelişki yaratır.
Kullanıcı bir turun bütün değişikliklerini tek adımda geri alır.
Kullanıcının notu belgenin belli bir yerine bağlıdır ve ajan o yeri birlikte alır.
Her konuşma kendi belgesine ve oturumuna aittir, başka plana karışmaz.
Kullanıcı kendi API anahtarını girince hazır ajan uygulamanın içinde çalışır ve seçilen parçayı terminal açmadan açıklar.
Kullanıcının dışarıdaki kendi ajanı da aynı belgeye bağlanır.

### Okumak önce gelir

Belge ekranın sahibidir, araçlar gerekince görünür.
Yazılan metin sonuçta göründüğü yerde ve biçimde düzenlenir.
Bir düğmenin ne açtığı basmadan anlaşılır ve her sık işin klavye yolu vardır.
Yazı tipi, boyut ve satır genişliği okuyanın seçimidir.

### Çekirdek küçük kalır, görünümler eklenir

Belge çekirdeği arayüzden bağımsızdır.
Editör planı, plan da panoyu bilmez.
Yeni bir harita ya da akış türü ayrı bir eklentidir ve ortak belge komutlarını kullanır.
Serbest çizim tahtası eklenti değildir: uygulamada hazır gelir, ayrı sekmede açılır.
Bu tahta kullanıcının kendi karalama yeridir: belgeye bağlanmaz ve ajan onu görmez.
Bir belge, kapalı alandaki özel çizim ve izin verilen adımlar dışında kod çalıştırmaz ve kendiliğinden ağdan içerik yüklemez.

### Scope

Foluma bir bulut hizmeti ya da proje yönetim sunucusu değildir.
Belge kullanıcının makinesindeki dosyadır.
Foluma kodu izlemez ve haritanın koda göre güncel olduğunu denetlemez, bunu kullanıcı ajana sorar.
Harita etkileşimli HTML ya da PDF olarak dışa verilir ve alan kişi onu okur, belgeyi değiştirmez.

Bir değişiklik, teknik bir konuyu daha kolay okutuyor, gösteriyor ya da aynı belge üzerinden değiştirtiyorsa uyar.
Bir değişiklik, belgenin dışında ikinci bir gerçek kaynak kuruyorsa, ajana geri alınamayan bir yazma yolu açıyorsa ya da anlatmayan görsel ekliyorsa reddedilir.
