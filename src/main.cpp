// KumbaraBank - küçük banka programı
#include <cmath>
#include <compare>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace banka {

// E2: hata sınıfları
struct BankaHatasi : std::runtime_error { using std::runtime_error::runtime_error; };
struct YetersizBakiye : BankaHatasi { using BankaHatasi::BankaHatasi; };
struct HesapBulunamadi : BankaHatasi { using BankaHatasi::BankaHatasi; };
struct VadeDolmadi : BankaHatasi { using BankaHatasi::BankaHatasi; };

std::string iki(long long n) { return (n < 10 ? "0" : "") + std::to_string(n); }  // 5 -> "05"

// Parayı kuruş olarak tutuyoruz, çünkü double küsuratta hata yapıyor
class Para {
public:
    explicit Para(long long kurus = 0) : kurus_(kurus) {}
    long long kurus() const { return kurus_; }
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

struct Tarih {
    int yil = 2026, ay = 11, gun = 30;
    auto operator<=>(const Tarih&) const = default;
};
int sonGun(int yil, int ay) {
    if (ay == 2) return (yil % 4 == 0 && yil % 100 != 0) || yil % 400 == 0 ? 29 : 28;
    return ay == 4 || ay == 6 || ay == 9 || ay == 11 ? 30 : 31;
}
std::ostream& operator<<(std::ostream& os, const Tarih& t) { return os << t.yil << '-' << iki(t.ay) << '-' << iki(t.gun); }
std::istream& operator>>(std::istream& is, Tarih& t) {
    is >> t.yil >> t.ay >> t.gun;
    if (t.ay < 1 || t.ay > 12 || t.gun < 1 || t.gun > sonGun(t.yil, t.ay)) is.setstate(std::ios::failbit);
    return is;
}
std::string duz(const Tarih& t) {  // dosyaya "2027 5 1" diye yazmak için
    return std::to_string(t.yil) + " " + std::to_string(t.ay) + " " + std::to_string(t.gun);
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

// Kendi kuyruğumuz: ilk giren ilk çıkar
template <typename T>
class Kuyruk {
    struct Dugum {
        T deger;
        std::unique_ptr<Dugum> sonraki;
    };
public:
    class const_iterator {  // for döngüsüyle gezebilmek için
    public:
        const_iterator(const Dugum* d) : d_(d) {}
        const T& operator*() const { return d_->deger; }
        const_iterator& operator++() { d_ = d_->sonraki.get(); return *this; }
        bool operator!=(const const_iterator& o) const { return d_ != o.d_; }
    private:
        const Dugum* d_;
    };
    void ekle(const T& deger) {
        std::unique_ptr<Dugum>* yer = &bas_;
        while (*yer) yer = &(*yer)->sonraki;  // ilk boş yere kadar yürü
        *yer = std::make_unique<Dugum>(Dugum{deger, nullptr});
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
    auto begin() const { return kuyruk_.begin(); }
    auto end() const { return kuyruk_.end(); }
private:
    Kuyruk<T> kuyruk_;
    std::size_t kapasite_;
};

class Hesap {
public:
    Hesap(const std::string& no) : no_(no) {}
    Hesap(const Hesap&) = delete;  // hesap kopyalanamaz
    Hesap& operator=(const Hesap&) = delete;
    virtual ~Hesap() = default;

    std::string no() const { return no_; }
    Para bakiye() const { return bakiye_; }
    const SinirliGunluk<Islem>& gunluk() const { return gunluk_; }

    void paraYatir(Para t, const Tarih& bugun, Tur tur = Tur::Yatirma) {
        pozitifMi(t);
        isle(tur, t, t, bugun);
    }
    void paraCek(Para t, const Tarih& bugun, Tur tur = Tur::Cekme) {
        pozitifMi(t);
        if (!cekilebilirMi(t, bugun)) throw YetersizBakiye(no_ + ": bakiye ya da limit yetersiz.");
        isle(tur, t, Para(0) - t, bugun);
    }
    void kayitEkle(const Islem& i) {  // dosyadan yüklerken de kullanılıyor
        bakiye_ = i.sonBakiye;
        gunluk_.ekle(i);
    }
    virtual void aySonu(const Tarih& bugun) = 0;
    virtual std::string ozet() const = 0;
    virtual std::string tanim() const = 0;  // dosyaya yazılacak satır

protected:
    virtual bool cekilebilirMi(Para t, const Tarih&) const { return t <= bakiye_; }
    void isle(Tur tur, Para tutar, Para degisim, const Tarih& bugun) { kayitEkle({tur, tutar, bakiye_ + degisim, bugun}); }
    template <typename T>
    std::string yazi(const std::string& tur, const std::string& etiket, const T& deger) const {
        std::ostringstream os;
        os << "[" << tur << "] " << no_ << "  bakiye " << bakiye_ << "  (" << etiket << " " << deger << ")";
        return os.str();
    }

private:
    static void pozitifMi(Para t) {
        if (t <= Para(0)) throw BankaHatasi("Tutar sıfırdan büyük olmalı.");
    }
    std::string no_;
    Para bakiye_;
    SinirliGunluk<Islem> gunluk_{10};
};
std::ostream& operator<<(std::ostream& os, const Hesap& h) { return os << h.ozet(); }

class VadesizHesap : public Hesap {
public:
    VadesizHesap(const std::string& no, Para ekLimit) : Hesap(no), ekLimit_(ekLimit) {}
    void aySonu(const Tarih& bugun) override { isle(Tur::Ucret, Para(500), Para(-500), bugun); }  // 5 TL
    std::string ozet() const override { return yazi("Vadesiz", "ek hesap limiti", ekLimit_); }
    std::string tanim() const override { return "V " + no() + " " + std::to_string(ekLimit_.kurus()); }
protected:
    bool cekilebilirMi(Para t, const Tarih&) const override { return t <= bakiye() + ekLimit_; }
private:
    Para ekLimit_;
};

class VadeliHesap : public Hesap {
public:
    VadeliHesap(const std::string& no, Tarih vade, double yillikFaiz) : Hesap(no), vade_(vade), faiz_(yillikFaiz) {}
    void aySonu(const Tarih& bugun) override {
        Para faiz = bakiye().yuzde(faiz_ / 12);
        if (bugun <= vade_ && faiz > Para(0)) isle(Tur::Faiz, faiz, faiz, bugun);
    }
    std::string ozet() const override { return yazi("Vadeli", "vade", vade_); }
    std::string tanim() const override { return "D " + no() + " " + duz(vade_) + " " + std::to_string(faiz_); }
protected:
    bool cekilebilirMi(Para t, const Tarih& bugun) const override {
        if (bugun < vade_) throw VadeDolmadi("Vade dolmadan çekilemez: " + ozet());
        return t <= bakiye();
    }
private:
    Tarih vade_;
    double faiz_;
};

// Kartta eksi bakiye borç demek, ay sonunda borca %4 faiz eklenir
class KrediKartiHesabi : public Hesap {
public:
    KrediKartiHesabi(const std::string& no, Para limit) : Hesap(no), limit_(limit) {}
    void aySonu(const Tarih& bugun) override {
        Para faiz = (Para(0) - bakiye()).yuzde(4);
        if (faiz > Para(0)) isle(Tur::Faiz, faiz, Para(0) - faiz, bugun);
    }
    std::string ozet() const override { return yazi("Kredi Kartı", "limit", limit_); }
    std::string tanim() const override { return "K " + no() + " " + std::to_string(limit_.kurus()); }
protected:
    bool cekilebilirMi(Para t, const Tarih&) const override { return t <= bakiye() + limit_; }
private:
    Para limit_;
};

// E1: hesap numarasından yerini hemen bulmak için
template <typename T>
class HashTablosu {
public:
    void ekle(const std::string& a, const T& d) { kova_[sira(a)].push_back({a, d}); }
    const T* bul(const std::string& a) const {
        for (const auto& k : kova_[sira(a)])
            if (k.first == a) return &k.second;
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

// E3: öbek, en büyük eleman hep en başta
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
        for (std::size_t i = 0, c = 1; c < v_.size(); i = c, c = 2 * c + 1) {
            if (c + 1 < v_.size() && v_[c] < v_[c + 1]) ++c;
            if (!(v_[i] < v_[c])) break;
            std::swap(v_[i], v_[c]);
        }
        return tepe;
    }
    bool bosMu() const { return v_.empty(); }
private:
    std::vector<T> v_;
};

// E4: küçükler sola, büyükler sağa; soldan sağa gezince sıralı çıkar
template <typename T>
class AramaAgaci {
    struct Dugum {
        T deger;
        std::unique_ptr<Dugum> sol, sag;
    };
public:
    void ekle(const T& d) { ekle(kok_, d); }
    template <typename F>
    void gez(F is) const { gez(kok_.get(), is); }
private:
    static void ekle(std::unique_ptr<Dugum>& n, const T& d) {
        if (!n) n = std::make_unique<Dugum>(Dugum{d, nullptr, nullptr});
        else ekle(d < n->deger ? n->sol : n->sag, d);
    }
    template <typename F>
    static void gez(const Dugum* n, F& is) {
        if (!n) return;
        gez(n->sol.get(), is);
        is(n->deger);
        gez(n->sag.get(), is);
    }
    std::unique_ptr<Dugum> kok_;
};

// Türkçe harfler sıralamada en sona düşmesin diye: "Ç" -> "C~"
std::string anahtar(std::string ad) {
    const char* h[] = {"Ç", "C~", "Ğ", "G~", "İ", "I~", "Ö", "O~", "Ş", "S~", "Ü", "U~",
                       "ç", "c~", "ğ", "g~", "ı", "h~", "ö", "o~", "ş", "s~", "ü", "u~"};
    for (int i = 0; i < 24; i += 2)
        for (auto p = ad.find(h[i]); p != std::string::npos; p = ad.find(h[i])) ad.replace(p, 2, h[i + 1]);
    return ad;
}

// E5: kendi şablon algoritmalarımız
template <typename T, typename K>
std::vector<T> filtrele(const std::vector<T>& v, K kosul) {
    std::vector<T> sonuc;
    for (const T& x : v)
        if (kosul(x)) sonuc.push_back(x);
    return sonuc;
}
template <typename T, typename A>
Para topla(const std::vector<T>& v, A al) {
    Para toplam;
    for (const T& x : v) toplam += al(x);
    return toplam;
}
template <typename T, typename O>
void sirala(std::vector<T>& v, O once) {
    for (std::size_t i = 0; i < v.size(); ++i)
        for (std::size_t j = i + 1; j < v.size(); ++j)
            if (once(v[j], v[i])) std::swap(v[i], v[j]);
}

class Musteri {
public:
    Musteri(const std::string& ad) : ad_(ad) {}
    std::string ad() const { return ad_; }
    const std::vector<std::shared_ptr<Hesap>>& hesaplar() const { return hesaplar_; }
    void hesapBagla(std::shared_ptr<Hesap> h) { hesaplar_.push_back(h); }
    Hesap& hesap(std::size_t i) { return *hesaplar_.at(i); }
    bool sahipMi(const std::string& no) const {
        for (const auto& h : hesaplar_)
            if (h->no() == no) return true;
        return false;
    }
private:
    std::string ad_;
    std::vector<std::shared_ptr<Hesap>> hesaplar_;
};

class Banka {
public:
    using Liste = std::vector<std::shared_ptr<Hesap>>;
    Tarih bugun() const { return bugun_; }
    int musteriEkle(const std::string& ad) {
        if (ad.empty()) throw BankaHatasi("Ad boş olamaz.");
        musteriler_.emplace_back(ad);
        return static_cast<int>(musteriler_.size());  // müşteri numarası
    }
    Musteri& musteri(int no) {
        if (no < 1 || no > static_cast<int>(musteriler_.size())) throw BankaHatasi("Müşteri yok.");
        return musteriler_[no - 1];
    }
    std::string yeniNo() const { return "TR" + std::to_string(10001 + hesaplar_.size()).substr(1); }  // TR0001
    std::shared_ptr<Hesap> hesap(const std::string& no) const {
        const std::size_t* yer = tablo_.bul(no);
        if (!yer) throw HesapBulunamadi("Hesap bulunamadı: " + no);
        return hesaplar_[*yer];
    }
    void hesapEkle(std::shared_ptr<Hesap> h, int musteriNo) {
        musteri(musteriNo).hesapBagla(h);  // müşteri yoksa hesap da eklenmez
        hesapKoy(h);
    }
    void ortakEkle(const std::string& no, int musteriNo) {
        auto h = hesap(no);
        if (musteri(musteriNo).sahipMi(no)) throw BankaHatasi("Bu müşteri zaten hesabın sahibi.");
        musteri(musteriNo).hesapBagla(h);
    }
    std::string sahipler(const std::string& no) const {
        std::string adlar;
        for (const auto& m : musteriler_)
            if (m.sahipMi(no)) adlar += (adlar.empty() ? "" : ", ") + m.ad();
        return adlar;
    }
    void havale(const std::string& kaynakNo, const std::string& hedefNo, Para t) {
        auto kaynak = hesap(kaynakNo), hedef = hesap(hedefNo);
        if (kaynak == hedef) throw BankaHatasi("Aynı hesaba havale yapılamaz.");
        kaynak->paraCek(t, bugun_, Tur::HavaleGiden);  // hata olursa burada durur, hiçbir şey değişmez
        hedef->paraYatir(t, bugun_, Tur::HavaleGelen);
    }
    std::size_t aySonunuIslet() {
        bugun_.ay = bugun_.ay % 12 + 1;
        if (bugun_.ay == 1) ++bugun_.yil;
        bugun_.gun = sonGun(bugun_.yil, bugun_.ay);
        for (auto& h : hesaplar_) h->aySonu(bugun_);
        return hesaplar_.size();
    }
    std::vector<std::pair<Para, std::string>> enBuyukIslemler(std::size_t n) const {
        Obek<std::pair<Para, std::string>> obek;
        for (const auto& h : hesaplar_)
            for (const auto& i : h->gunluk()) {
                std::ostringstream os;
                os << h->no() << "  " << i;
                obek.ekle({i.tutar, os.str()});
            }
        std::vector<std::pair<Para, std::string>> sonuc;
        while (sonuc.size() < n && !obek.bosMu()) sonuc.push_back(obek.cikar());
        return sonuc;
    }
    std::vector<std::string> musteriDizini() const {
        AramaAgaci<std::pair<std::string, std::string>> agac;  // {sıralama anahtarı, ad}
        for (const auto& m : musteriler_) agac.ekle({anahtar(m.ad()), m.ad()});
        std::vector<std::string> adlar;
        agac.gez([&](const auto& k) { adlar.push_back(k.second); });
        return adlar;
    }
    Liste eksiBakiyeliler() const {
        return filtrele(hesaplar_, [](const auto& h) { return h->bakiye() < Para(0); });
    }
    Para toplamMevduat() const {
        return topla(hesaplar_, [](const auto& h) { return h->bakiye() > Para(0) ? h->bakiye() : Para(0); });
    }
    Liste bakiyeyeGoreSirali() const {
        Liste v = hesaplar_;
        sirala(v, [](const auto& a, const auto& b) { return a->bakiye() > b->bakiye(); });
        return v;
    }
    // E6: T tarih, V/D/K hesap, I işlem, M müşteri, S müşterinin hesabı
    void kaydet(std::ostream& os) const {
        os << "T " << duz(bugun_) << '\n';
        for (const auto& h : hesaplar_) {
            os << h->tanim() << '\n';
            for (const auto& i : h->gunluk())
                os << "I " << static_cast<int>(i.tur) << ' ' << i.tutar.kurus() << ' ' << i.sonBakiye.kurus() << ' ' << duz(i.tarih) << '\n';
        }
        for (const auto& m : musteriler_) {
            os << "M " << m.ad() << '\n';
            for (const auto& h : m.hesaplar()) os << "S " << h->no() << '\n';
        }
    }
    // Önce yeni bir bankaya okuyoruz; dosya bozuksa eldeki veri aynı kalıyor
    void yukle(std::istream& is) {
        if (!is) throw BankaHatasi("Dosya açılamadı.");
        Banka yeni;
        std::string etiket, no, ad;
        while (is >> etiket) {
            long long a = 0, b = 0;
            Tarih t;
            double faiz = 0;
            int tur = 0;
            if (etiket == "T") is >> yeni.bugun_;
            else if (etiket == "V" && is >> no >> a) yeni.hesapKoy(std::make_shared<VadesizHesap>(no, Para(a)));
            else if (etiket == "D" && is >> no >> t >> faiz) yeni.hesapKoy(std::make_shared<VadeliHesap>(no, t, faiz));
            else if (etiket == "K" && is >> no >> a) yeni.hesapKoy(std::make_shared<KrediKartiHesabi>(no, Para(a)));
            else if (etiket == "I" && is >> tur >> a >> b >> t && tur >= 0 && tur <= 5 && !yeni.hesaplar_.empty())
                yeni.hesaplar_.back()->kayitEkle({static_cast<Tur>(tur), Para(a), Para(b), t});
            else if (etiket == "M" && std::getline(is >> std::ws, ad)) yeni.musteriEkle(ad);
            else if (etiket == "S" && is >> no) yeni.ortakEkle(no, static_cast<int>(yeni.musteriler_.size()));
            else throw BankaHatasi("Dosya bozuk.");
            if (!is) throw BankaHatasi("Dosya bozuk.");
        }
        *this = std::move(yeni);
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
        auto kart = std::make_shared<KrediKartiHesabi>(yeniNo(), Para(500000));
        kart->paraCek(Para(80000), {2026, 11, 20});
        hesapEkle(kart, cigdem);
    }
private:
    void hesapKoy(std::shared_ptr<Hesap> h) {
        tablo_.ekle(h->no(), hesaplar_.size());
        hesaplar_.push_back(h);
    }
    Tarih bugun_;
    Liste hesaplar_;
    std::vector<Musteri> musteriler_;
    HashTablosu<std::size_t> tablo_;
};

}  // namespace banka

#ifndef TEST_MODU  // testler menüyü almıyor
using namespace banka;

std::string satirOku(const std::string& soru) {
    std::cout << soru;
    std::string s;
    if (!std::getline(std::cin, s)) std::exit(0);
    return s;
}
// Sayı ya da tarih okur, yanlışsa tekrar sorar
template <typename T>
T oku(const std::string& soru) {
    while (true) {
        std::string s = satirOku(soru);
        for (char& c : s)
            if (c == ',') c = '.';  // 12,50 de olsun
        std::istringstream akis(s);
        T x{};
        if (akis >> x && (akis >> std::ws).eof()) return x;
        std::cout << "Hatalı giriş.\n";
    }
}
Para paraOku(const std::string& soru) { return Para(std::llround(oku<double>(soru) * 100)); }

void hesapAc(Banka& b) {
    int m = oku<int>("Müşteri no: ");
    b.musteri(m);  // yoksa baştan hata versin
    int tur = oku<int>("1 Vadesiz, 2 Vadeli, 3 Kredi kartı: ");
    std::string no = b.yeniNo();
    if (tur == 1) b.hesapEkle(std::make_shared<VadesizHesap>(no, paraOku("Ek hesap limiti: ")), m);
    else if (tur == 3) b.hesapEkle(std::make_shared<KrediKartiHesabi>(no, paraOku("Kart limiti: ")), m);
    else if (tur == 2) {
        Para tutar = paraOku("Yatırılacak tutar: ");
        Tarih vade = oku<Tarih>("Vade (yıl ay gün): ");
        if (vade <= b.bugun()) throw BankaHatasi("Vade bugünden sonra olmalı.");
        auto h = std::make_shared<VadeliHesap>(no, vade, oku<double>("Yıllık faiz (%): "));
        h->paraYatir(tutar, b.bugun());
        b.hesapEkle(h, m);
    } else throw BankaHatasi("Böyle bir hesap türü yok.");
    std::cout << "Açıldı: " << *b.hesap(no) << '\n';
}

int main() {
#ifdef _WIN32
    std::system("chcp 65001 > nul < nul");  // Türkçe harfler için
#endif
    Banka b;
    while (true) {
        std::cout << "\n====== KumbaraBank ====== (tarih: " << b.bugun() << ")\n"
                  << " 1) Müşteri ekle    2) Hesap aç            3) Ortak ekle   4) Para yatır   5) Para çek\n"
                  << " 6) Havale          7) Hesap özeti         8) Ay sonunu işlet   9) Örnek veri\n"
                  << "10) Müşteri dizini 11) En büyük işlemler  12) Raporlar    13) Kaydet      14) Yükle   0) Çıkış\n";
        int secim = oku<int>("Seçiminiz: ");
        if (secim == 0) break;
        try {
            if (secim == 1) {
                int no = b.musteriEkle(satirOku("Ad soyad: "));
                std::cout << "Müşteri no: " << no << '\n';
            } else if (secim == 2) {
                hesapAc(b);
            } else if (secim == 3) {
                std::string no = satirOku("Hesap no: ");
                b.ortakEkle(no, oku<int>("Müşteri no: "));
                std::cout << "Ortak eklendi.\n";
            } else if (secim == 4 || secim == 5) {
                auto h = b.hesap(satirOku("Hesap no: "));
                Para t = paraOku("Tutar (TL): ");
                if (secim == 4) h->paraYatir(t, b.bugun());
                else h->paraCek(t, b.bugun());
                std::cout << "Tamam: " << *h << '\n';
            } else if (secim == 6) {
                std::string kaynak = satirOku("Kaynak hesap no: "), hedef = satirOku("Hedef hesap no: ");
                b.havale(kaynak, hedef, paraOku("Tutar (TL): "));
                std::cout << "Havale yapıldı.\n";
            } else if (secim == 7) {
                auto h = b.hesap(satirOku("Hesap no: "));
                std::cout << *h << "\nSahipler: " << b.sahipler(h->no()) << "\nSon işlemler:\n";
                for (const auto& i : h->gunluk()) std::cout << "  " << i << '\n';
            } else if (secim == 8) {
                std::size_t adet = b.aySonunuIslet();
                std::cout << "Ay sonu işlendi (" << b.bugun() << "), " << adet << " hesap.\n";
            } else if (secim == 9) {
                b.ornekVeri();
                std::cout << "Örnek veri yüklendi.\n";
            } else if (secim == 10) {
                for (const auto& ad : b.musteriDizini()) std::cout << "  " << ad << '\n';
            } else if (secim == 11) {
                for (const auto& k : b.enBuyukIslemler(10)) std::cout << "  " << k.second << '\n';
            } else if (secim == 12) {
                for (const auto& h : b.bakiyeyeGoreSirali()) std::cout << "  " << *h << '\n';
                std::cout << "Eksi bakiyeli:";
                for (const auto& h : b.eksiBakiyeliler()) std::cout << ' ' << h->no();
                std::cout << "\nToplam mevduat: " << b.toplamMevduat() << '\n';
            } else if (secim == 13) {
                std::ofstream dosya("banka.txt");
                b.kaydet(dosya);
                if (!dosya) throw BankaHatasi("Dosyaya yazılamadı.");
                std::cout << "banka.txt dosyasına kaydedildi.\n";
            } else if (secim == 14) {
                std::ifstream dosya("banka.txt");
                b.yukle(dosya);
                std::cout << "Yüklendi.\n";
            }
        } catch (const BankaHatasi& e) {
            std::cout << e.what() << '\n';
        }
    }
}
#endif
