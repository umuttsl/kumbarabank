// KumbaraBank - küçük banka programı (Yazılım Geliştirme I dönem projesi)
#include <compare>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace banka {

// ================= Para, Tarih, Islem =================

std::string iki(long long n) { return (n < 10 ? "0" : "") + std::to_string(n); }   // 5 -> "05"

// Parayı kuruş olarak tam sayıda tutuyoruz, çünkü double küsuratta hata yapıyor
class Para {
public:
    explicit Para(long long kurus = 0) : kurus_(kurus) {}
    Para operator+(Para p) const { return Para(kurus_ + p.kurus_); }
    Para operator-(Para p) const { return Para(kurus_ - p.kurus_); }
    Para operator*(int n) const { return Para(kurus_ * n); }
    Para& operator+=(Para p) { kurus_ += p.kurus_; return *this; }
    auto operator<=>(const Para&) const = default;
    Para yuzde(double oran) const { return Para(std::llround(kurus_ * oran / 100.0)); }
    std::string metin() const {
        long long k = std::llabs(kurus_);
        return (kurus_ < 0 ? "-" : "") + std::to_string(k / 100) + "," + iki(k % 100) + " TL";
    }

private:
    long long kurus_;
};
Para operator*(int n, Para p) { return p * n; }
std::ostream& operator<<(std::ostream& os, Para p) { return os << p.metin(); }

int gunSayisi(int yil, int ay) {
    if (ay == 2) return (yil % 4 == 0 && yil % 100 != 0) || yil % 400 == 0 ? 29 : 28;
    return ay == 4 || ay == 6 || ay == 9 || ay == 11 ? 30 : 31;
}

struct Tarih {
    int yil = 2026, ay = 11, gun = 30;
    auto operator<=>(const Tarih&) const = default;   // önce yıl, sonra ay, sonra gün
    std::string metin() const { return std::to_string(yil) + "-" + iki(ay) + "-" + iki(gun); }
    Tarih sonrakiAySonu() const {
        int y = ay == 12 ? yil + 1 : yil;
        int a = ay % 12 + 1;
        return {y, a, gunSayisi(y, a)};
    }
};
std::ostream& operator<<(std::ostream& os, const Tarih& t) { return os << t.metin(); }
std::istream& operator>>(std::istream& is, Tarih& t) {
    is >> t.yil >> t.ay >> t.gun;
    if (t.ay < 1 || t.ay > 12 || t.gun < 1 || t.gun > gunSayisi(t.yil, t.ay)) is.setstate(std::ios::failbit);
    return is;
}

enum class Tur { Yatirma, Cekme, HavaleGiden, HavaleGelen, Faiz, Ucret };

struct Islem {
    Tur tur;
    Para tutar, sonBakiye;
    Tarih tarih;
};
std::ostream& operator<<(std::ostream& os, const Islem& i) {
    const char* adlar[] = {"YATIRMA", "CEKME", "HAVALE-GIDEN", "HAVALE-GELEN", "FAIZ", "UCRET"};
    return os << i.tarih << "  " << adlar[static_cast<int>(i.tur)] << "  " << i.tutar << "  bakiye " << i.sonBakiye;
}

// ================= Kuyruk ve günlük =================

// İlk giren ilk çıkar. Her kutu (düğüm) bir sonrakini tutuyor.
template <typename T>
class Kuyruk {
    struct Dugum {
        T deger;
        std::unique_ptr<Dugum> sonraki;
    };

public:
    class const_iterator {   // for döngüsüyle gezebilmek için
    public:
        const_iterator(const Dugum* d) : d_(d) {}
        const T& operator*() const { return d_->deger; }
        const_iterator& operator++() { d_ = d_->sonraki.get(); return *this; }
        bool operator!=(const const_iterator& o) const { return d_ != o.d_; }

    private:
        const Dugum* d_;
    };

    void ekle(const T& deger) {
        auto yeni = std::make_unique<Dugum>(Dugum{deger, nullptr});
        Dugum* adres = yeni.get();
        if (!bas_) bas_ = std::move(yeni);
        else son_->sonraki = std::move(yeni);
        son_ = adres;
        ++boyut_;
    }
    void cikar() {
        if (!bas_) return;
        bas_ = std::move(bas_->sonraki);
        --boyut_;
    }
    std::size_t boyut() const { return boyut_; }
    const_iterator begin() const { return bas_.get(); }
    const_iterator end() const { return nullptr; }

private:
    std::unique_ptr<Dugum> bas_;
    Dugum* son_ = nullptr;
    std::size_t boyut_ = 0;
};

// Sadece son N kaydı tutar
template <typename T>
class SinirliGunluk {
public:
    explicit SinirliGunluk(std::size_t kapasite) : kapasite_(kapasite) {}
    void ekle(const T& kayit) {
        kuyruk_.ekle(kayit);
        if (kuyruk_.boyut() > kapasite_) kuyruk_.cikar();
    }
    std::size_t boyut() const { return kuyruk_.boyut(); }
    auto begin() const { return kuyruk_.begin(); }
    auto end() const { return kuyruk_.end(); }

private:
    Kuyruk<T> kuyruk_;
    std::size_t kapasite_;
};

// ================= Hatalar ve hesaplar =================

struct BankaHatasi : std::runtime_error { using std::runtime_error::runtime_error; };
struct YetersizBakiye : BankaHatasi { using BankaHatasi::BankaHatasi; };
struct HesapBulunamadi : BankaHatasi { using BankaHatasi::BankaHatasi; };
struct VadeDolmadi : BankaHatasi { using BankaHatasi::BankaHatasi; };

class Hesap {
public:
    Hesap(std::string no) : no_(no) {}
    Hesap(const Hesap&) = delete;   // hesap kopyalanamaz
    Hesap& operator=(const Hesap&) = delete;
    virtual ~Hesap() = default;

    const std::string& no() const { return no_; }
    Para bakiye() const { return bakiye_; }
    const SinirliGunluk<Islem>& gunluk() const { return gunluk_; }

    void paraCek(Para t, const Tarih& bugun, Tur tur = Tur::Cekme) {
        if (t <= Para(0)) throw BankaHatasi("Tutar sıfırdan büyük olmalı.");
        if (!cekilebilirMi(t, bugun)) throw YetersizBakiye(no_ + ": bakiye ya da limit yetersiz.");
        isle(tur, t, Para(0) - t, bugun);
    }
    void paraYatir(Para t, const Tarih& bugun, Tur tur = Tur::Yatirma) {
        if (t <= Para(0)) throw BankaHatasi("Tutar sıfırdan büyük olmalı.");
        isle(tur, t, t, bugun);
    }
    virtual void aySonu(const Tarih& bugun) = 0;
    virtual std::string ozet() const = 0;

protected:
    virtual bool cekilebilirMi(Para t, const Tarih&) const { return t <= bakiye_; }
    void isle(Tur tur, Para tutar, Para degisim, const Tarih& bugun) {
        bakiye_ += degisim;
        gunluk_.ekle({tur, tutar, bakiye_, bugun});
    }

private:
    std::string no_;
    Para bakiye_;
    SinirliGunluk<Islem> gunluk_{10};
};
std::ostream& operator<<(std::ostream& os, const Hesap& h) { return os << h.ozet(); }

class VadesizHesap : public Hesap {
public:
    VadesizHesap(std::string no, Para ekLimit) : Hesap(no), ekLimit_(ekLimit) {}
    void aySonu(const Tarih& bugun) override { isle(Tur::Ucret, Para(500), Para(-500), bugun); }
    std::string ozet() const override {
        return "[Vadesiz] " + no() + "  bakiye " + bakiye().metin() + "  (ek hesap limiti " + ekLimit_.metin() + ")";
    }

protected:
    bool cekilebilirMi(Para t, const Tarih&) const override { return t <= bakiye() + ekLimit_; }

private:
    Para ekLimit_;
};

class VadeliHesap : public Hesap {
public:
    VadeliHesap(std::string no, Tarih vade, double yillikFaiz) : Hesap(no), vade_(vade), faiz_(yillikFaiz) {}
    void aySonu(const Tarih& bugun) override {
        Para faiz = bakiye().yuzde(faiz_ / 12);
        if (bugun <= vade_ && faiz > Para(0)) isle(Tur::Faiz, faiz, faiz, bugun);
    }
    std::string ozet() const override {
        return "[Vadeli] " + no() + "  bakiye " + bakiye().metin() + "  (vade " + vade_.metin() + ")";
    }

protected:
    bool cekilebilirMi(Para t, const Tarih& bugun) const override {
        if (bugun < vade_) throw VadeDolmadi(no() + ": vade dolmadan çekim yapılamaz (vade " + vade_.metin() + ").");
        return Hesap::cekilebilirMi(t, bugun);
    }

private:
    Tarih vade_;
    double faiz_;
};

// Kredi kartında eksi bakiye borç demek
class KrediKartiHesabi : public Hesap {
public:
    KrediKartiHesabi(std::string no, Para limit, double aylikFaiz) : Hesap(no), limit_(limit), faiz_(aylikFaiz) {}
    void aySonu(const Tarih& bugun) override {
        Para faiz = (Para(0) - bakiye()).yuzde(faiz_);
        if (faiz > Para(0)) isle(Tur::Faiz, faiz, Para(0) - faiz, bugun);
    }
    std::string ozet() const override {
        return "[Kredi Kartı] " + no() + "  bakiye " + bakiye().metin() + "  (limit " + limit_.metin() + ")";
    }

protected:
    bool cekilebilirMi(Para t, const Tarih&) const override { return t <= bakiye() + limit_; }

private:
    Para limit_;
    double faiz_;
};

// ================= Hash tablosu ve öbek =================

// Hesap numarasından yerini hemen bulmak için
template <typename T>
class HashTablosu {
public:
    void ekle(const std::string& anahtar, const T& deger) { kova_[sira(anahtar)].push_back({anahtar, deger}); }
    const T* bul(const std::string& anahtar) const {
        for (const auto& k : kova_[sira(anahtar)])
            if (k.first == anahtar) return &k.second;
        return nullptr;
    }

private:
    static std::size_t sira(const std::string& s) {
        std::size_t h = 0;
        for (unsigned char c : s) h = h * 31 + c;
        return h % 101;
    }
    std::vector<std::pair<std::string, T>> kova_[101];
};

// En büyük eleman hep en başta durur
template <typename T>
class Obek {
public:
    void ekle(const T& d) {
        v_.push_back(d);
        for (std::size_t i = v_.size() - 1; i > 0 && v_[(i - 1) / 2] < v_[i]; i = (i - 1) / 2)
            std::swap(v_[i], v_[(i - 1) / 2]);
    }
    T cikar() {
        T tepe = v_.at(0);
        v_[0] = v_.back();
        v_.pop_back();
        std::size_t i = 0;
        while (2 * i + 1 < v_.size()) {
            std::size_t c = 2 * i + 1;
            if (c + 1 < v_.size() && v_[c] < v_[c + 1]) ++c;
            if (!(v_[i] < v_[c])) break;
            std::swap(v_[i], v_[c]);
            i = c;
        }
        return tepe;
    }
    bool bosMu() const { return v_.empty(); }

private:
    std::vector<T> v_;
};

// ================= Ağaç ve rapor fonksiyonları =================

// Küçükler sola, büyükler sağa. Soldan sağa gezince sıralı çıkıyor.
template <typename T>
class AramaAgaci {
    struct Dugum {
        T deger;
        std::unique_ptr<Dugum> sol, sag;
    };

public:
    void ekle(const T& d) { ekle(kok_, d); }
    std::vector<T> sirali() const {
        std::vector<T> liste;
        gez(kok_.get(), liste);
        return liste;
    }

private:
    static void ekle(std::unique_ptr<Dugum>& n, const T& d) {
        if (!n) n = std::make_unique<Dugum>(Dugum{d, nullptr, nullptr});
        else ekle(d < n->deger ? n->sol : n->sag, d);
    }
    static void gez(const Dugum* n, std::vector<T>& liste) {
        if (!n) return;
        gez(n->sol.get(), liste);
        liste.push_back(n->deger);
        gez(n->sag.get(), liste);
    }
    std::unique_ptr<Dugum> kok_;
};

// Türkçe harfler sıralamada Z'den sonraya düşmesin diye: "Ç" -> "C~"
std::string siraAnahtari(std::string ad) {
    const std::pair<const char*, const char*> harfler[] = {
        {"Ç", "C~"}, {"Ğ", "G~"}, {"İ", "I~"}, {"Ö", "O~"}, {"Ş", "S~"}, {"Ü", "U~"},
        {"ç", "c~"}, {"ğ", "g~"}, {"ı", "h~"}, {"ö", "o~"}, {"ş", "s~"}, {"ü", "u~"}};
    for (const auto& [harf, yeni] : harfler)
        for (auto p = ad.find(harf); p != std::string::npos; p = ad.find(harf)) ad.replace(p, 2, yeni);
    return ad;
}

template <typename T, typename Kosul>
std::vector<T> filtrele(const std::vector<T>& v, Kosul kosul) {
    std::vector<T> sonuc;
    for (const T& x : v)
        if (kosul(x)) sonuc.push_back(x);
    return sonuc;
}
template <typename T, typename Al>
Para topla(const std::vector<T>& v, Al al) {
    Para toplam;
    for (const T& x : v) toplam += al(x);
    return toplam;
}
template <typename T, typename Once>
void sirala(std::vector<T>& v, Once once) {
    for (std::size_t i = 0; i < v.size(); ++i)
        for (std::size_t j = i + 1; j < v.size(); ++j)
            if (once(v[j], v[i])) std::swap(v[i], v[j]);
}

// ================= Müşteri ve banka =================

class Musteri {
public:
    Musteri(int no, std::string ad) : no_(no), ad_(ad) {}
    int no() const { return no_; }
    const std::string& ad() const { return ad_; }
    void hesapBagla(std::shared_ptr<Hesap> h) { hesaplar_.push_back(h); }
    Hesap& hesap(std::size_t i) { return *hesaplar_.at(i); }
    bool sahipMi(const std::string& hesapNo) const {
        for (const auto& h : hesaplar_)
            if (h->no() == hesapNo) return true;
        return false;
    }

private:
    int no_;
    std::string ad_;
    std::vector<std::shared_ptr<Hesap>> hesaplar_;
};

struct HesapIslemi {
    std::string no;
    Islem islem;
    bool operator<(const HesapIslemi& o) const { return islem.tutar < o.islem.tutar; }
};

class Banka {
public:
    const Tarih& bugun() const { return bugun_; }

    int musteriEkle(const std::string& ad) {
        if (ad.empty()) throw BankaHatasi("Ad boş olamaz.");
        int no = static_cast<int>(musteriler_.size()) + 1;
        musteriler_.emplace_back(no, ad);
        return no;
    }
    Musteri& musteri(int no) {
        if (no < 1 || no > static_cast<int>(musteriler_.size())) throw BankaHatasi("Müşteri bulunamadı.");
        return musteriler_[no - 1];
    }
    Hesap& hesap(const std::string& no) {
        const std::size_t* yer = tablo_.bul(no);
        if (!yer) throw HesapBulunamadi("Hesap bulunamadı: " + no);
        return *hesaplar_[*yer];
    }
    std::string yeniNo() const { return "TR" + std::to_string(10001 + hesaplar_.size()).substr(1); }

    void hesapEkle(std::shared_ptr<Hesap> h, int musteriNo) {
        Musteri& m = musteri(musteriNo);   // müşteri yoksa hesap da eklenmez
        tablo_.ekle(h->no(), hesaplar_.size());
        hesaplar_.push_back(h);
        m.hesapBagla(h);
    }
    void ortakEkle(const std::string& no, int musteriNo) {
        hesap(no);   // hesap yoksa burada hata verir
        Musteri& m = musteri(musteriNo);
        if (m.sahipMi(no)) throw BankaHatasi("Bu müşteri zaten hesabın sahibi.");
        m.hesapBagla(hesaplar_[*tablo_.bul(no)]);
    }
    std::vector<std::string> sahipler(const std::string& no) const {
        std::vector<std::string> adlar;
        for (const Musteri& m : musteriler_)
            if (m.sahipMi(no)) adlar.push_back(m.ad());
        return adlar;
    }
    void havale(const std::string& kaynakNo, const std::string& hedefNo, Para t) {
        Hesap& kaynak = hesap(kaynakNo);
        Hesap& hedef = hesap(hedefNo);
        if (&kaynak == &hedef) throw BankaHatasi("Aynı hesaba havale yapılamaz.");
        kaynak.paraCek(t, bugun_, Tur::HavaleGiden);   // hata olursa burada durur, hiçbir şey değişmez
        hedef.paraYatir(t, bugun_, Tur::HavaleGelen);
    }
    std::size_t aySonunuIslet() {
        bugun_ = bugun_.sonrakiAySonu();
        for (auto& h : hesaplar_) h->aySonu(bugun_);
        return hesaplar_.size();
    }

    std::vector<const Hesap*> hesapListesi() const {
        std::vector<const Hesap*> liste;
        for (const auto& h : hesaplar_) liste.push_back(h.get());
        return liste;
    }
    std::vector<HesapIslemi> enBuyukIslemler(std::size_t n) const {
        Obek<HesapIslemi> obek;
        for (const auto& h : hesaplar_)
            for (const auto& i : h->gunluk()) obek.ekle({h->no(), i});
        std::vector<HesapIslemi> sonuc;
        while (sonuc.size() < n && !obek.bosMu()) sonuc.push_back(obek.cikar());
        return sonuc;
    }
    std::vector<int> musteriDizini() const {   // ada göre sıralı müşteri numaraları
        AramaAgaci<std::pair<std::string, int>> agac;
        for (const Musteri& m : musteriler_) agac.ekle({siraAnahtari(m.ad()), m.no()});
        std::vector<int> nolar;
        for (const auto& k : agac.sirali()) nolar.push_back(k.second);
        return nolar;
    }
    std::vector<const Hesap*> eksiBakiyeliler() const {
        return filtrele(hesapListesi(), [](const Hesap* h) { return h->bakiye() < Para(0); });
    }
    Para toplamMevduat() const {
        auto artida = filtrele(hesapListesi(), [](const Hesap* h) { return h->bakiye() > Para(0); });
        return topla(artida, [](const Hesap* h) { return h->bakiye(); });
    }
    std::vector<const Hesap*> bakiyeyeGoreSirali() const {
        auto liste = hesapListesi();
        sirala(liste, [](const Hesap* a, const Hesap* b) { return a->bakiye() > b->bakiye(); });
        return liste;
    }

    void ornekVeri() {
        if (!musteriler_.empty()) throw BankaHatasi("Örnek veri sadece boş bankaya yüklenir.");
        int ayse = musteriEkle("Ayşe Yılmaz"), mehmet = musteriEkle("Mehmet Kaya"), cigdem = musteriEkle("Çiğdem Demir");

        auto ortak = std::make_shared<VadesizHesap>(yeniNo(), Para(100000));
        ortak->paraYatir(Para(200000), {2026, 11, 2});
        ortak->paraCek(Para(75000), {2026, 11, 17});
        hesapEkle(ortak, ayse);
        ortakEkle(ortak->no(), mehmet);

        auto vadeli = std::make_shared<VadeliHesap>(yeniNo(), Tarih{2027, 5, 1}, 30);
        vadeli->paraYatir(Para(1000000), {2026, 11, 5});
        hesapEkle(vadeli, ayse);

        auto kart = std::make_shared<KrediKartiHesabi>(yeniNo(), Para(500000), 4);
        kart->paraCek(Para(80000), {2026, 11, 20});
        hesapEkle(kart, cigdem);
    }

private:
    Tarih bugun_;
    std::vector<std::shared_ptr<Hesap>> hesaplar_;
    std::vector<Musteri> musteriler_;
    HashTablosu<std::size_t> tablo_;
};

}  // namespace banka

// ================= Menü =================
#ifndef TEST_MODU   // testler bu dosyayı içine alırken menüyü dışarıda bırakıyor
using namespace banka;

std::string satirOku(const std::string& soru) {
    std::cout << soru;
    std::string s;
    if (!std::getline(std::cin, s)) std::exit(0);
    return s;
}

// Sayı ya da tarih okur, yanlış yazılırsa tekrar sorar
template <typename T>
T oku(const std::string& soru) {
    while (true) {
        std::istringstream akis(satirOku(soru));
        T x{};
        if (akis >> x) return x;
        std::cout << "Hatalı giriş.\n";
    }
}

double sayiOku(const std::string& soru) {
    while (true) {
        std::string s = satirOku(soru);
        for (char& c : s)
            if (c == ',') c = '.';   // 12,50 de yazılabilsin
        std::istringstream akis(s);
        double x = 0;
        if (akis >> x && akis.eof() && x >= 0 && x <= 1e9) return x;
        std::cout << "500 ya da 12,50 gibi bir sayı yazın.\n";
    }
}
Para paraOku(const std::string& soru) { return Para(std::llround(sayiOku(soru) * 100)); }

void hesapAc(Banka& b) {
    int m = oku<int>("Müşteri no: ");
    b.musteri(m);   // müşteri yoksa boşuna soru sormayalım
    int tur = oku<int>("1 Vadesiz, 2 Vadeli, 3 Kredi kartı: ");
    std::string no = b.yeniNo();
    if (tur == 1) {
        b.hesapEkle(std::make_shared<VadesizHesap>(no, paraOku("Ek hesap limiti: ")), m);
    } else if (tur == 2) {
        Para tutar = paraOku("Yatırılacak tutar: ");
        Tarih vade = oku<Tarih>("Vade (yıl ay gün): ");
        double faiz = sayiOku("Yıllık faiz (%): ");
        if (vade <= b.bugun()) throw BankaHatasi("Vade bugünden sonra olmalı.");
        auto h = std::make_shared<VadeliHesap>(no, vade, faiz);
        h->paraYatir(tutar, b.bugun());
        b.hesapEkle(h, m);
    } else if (tur == 3) {
        b.hesapEkle(std::make_shared<KrediKartiHesabi>(no, paraOku("Kart limiti: "), 4), m);
    } else {
        throw BankaHatasi("Böyle bir hesap türü yok.");
    }
    std::cout << "Hesap açıldı: " << b.hesap(no) << '\n';
}

void ozetYaz(Banka& b) {
    std::string no = satirOku("Hesap no: ");
    const Hesap& h = b.hesap(no);
    std::cout << h << "\nSahipler: ";
    const char* ayrac = "";
    for (const auto& ad : b.sahipler(no)) {
        std::cout << ayrac << ad;
        ayrac = ", ";
    }
    std::cout << "\nSon işlemler (eskiden yeniye):\n";
    for (const auto& i : h.gunluk()) std::cout << "  " << i << '\n';
}

void calistir(Banka& b, int secim) {
    if (secim == 1) {
        int no = b.musteriEkle(satirOku("Ad soyad: "));
        std::cout << "Müşteri no: " << no << '\n';
    } else if (secim == 2) {
        hesapAc(b);
    } else if (secim == 3) {
        std::string no = satirOku("Hesap no: ");
        b.ortakEkle(no, oku<int>("Ortak olacak müşteri no: "));
        std::cout << "Ortak eklendi.\n";
    } else if (secim == 4 || secim == 5) {
        Hesap& h = b.hesap(satirOku("Hesap no: "));
        Para t = paraOku("Tutar (TL): ");
        if (secim == 4) h.paraYatir(t, b.bugun());
        else h.paraCek(t, b.bugun());
        std::cout << h << '\n';
    } else if (secim == 6) {
        std::string kaynak = satirOku("Kaynak hesap no: "), hedef = satirOku("Hedef hesap no: ");
        b.havale(kaynak, hedef, paraOku("Tutar (TL): "));
        std::cout << "Havale yapıldı.\n";
    } else if (secim == 7) {
        ozetYaz(b);
    } else if (secim == 8) {
        std::size_t adet = b.aySonunuIslet();
        std::cout << "Ay sonu işlendi (yeni tarih " << b.bugun() << "): " << adet << " hesap güncellendi.\n";
    } else if (secim == 9) {
        b.ornekVeri();
        std::cout << "Örnek veri yüklendi.\n";
    } else if (secim == 10) {
        for (int no : b.musteriDizini()) std::cout << "  " << b.musteri(no).ad() << " (no " << no << ")\n";
    } else if (secim == 11) {
        for (const auto& k : b.enBuyukIslemler(10)) std::cout << "  " << k.no << "  " << k.islem << '\n';
    } else if (secim == 12) {
        for (const Hesap* h : b.bakiyeyeGoreSirali()) std::cout << "  " << *h << '\n';
        std::cout << "Eksi bakiyeli:";
        for (const Hesap* h : b.eksiBakiyeliler()) std::cout << ' ' << h->no();
        std::cout << "\nToplam mevduat: " << b.toplamMevduat() << '\n';
    } else {
        std::cout << "Böyle bir seçenek yok.\n";
    }
}

int main() {
#ifdef _WIN32
    std::system("chcp 65001 > nul < nul");   // konsolda Türkçe harfler için
#endif
    Banka b;
    while (true) {
        std::cout << "\n====== KumbaraBank ======  (tarih: " << b.bugun() << ")\n"
                  << " 1) Müşteri ekle    2) Hesap aç           3) Ortak ekle\n"
                  << " 4) Para yatır      5) Para çek           6) Havale\n"
                  << " 7) Hesap özeti     8) Ay sonunu işlet    9) Örnek veri yükle\n"
                  << "10) Müşteri dizini 11) En büyük işlemler 12) Raporlar    0) Çıkış\n";
        int secim = oku<int>("Seçiminiz: ");
        if (secim == 0) return 0;
        try {
            calistir(b, secim);
        } catch (const HesapBulunamadi& e) {   // önce özel hata yakalanmalı
            std::cout << e.what() << "\nKayıtlı numaralar:";
            for (const Hesap* h : b.hesapListesi()) std::cout << ' ' << h->no();
            std::cout << '\n';
        } catch (const BankaHatasi& e) {
            std::cout << e.what() << '\n';
        }
    }
}
#endif
