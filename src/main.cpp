// KumbaraBank - küçük banka programı
#include <cmath>
#include <compare>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace banka {

std::string iki(long long n) { return (n < 10 ? "0" : "") + std::to_string(n); }  // 5 -> "05"

// Parayı kuruş olarak tutuyoruz, çünkü double küsuratta hata yapıyor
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
        auto yeni = std::make_unique<Dugum>(Dugum{deger, nullptr});
        ++boyut_;
        if (!bas_) {
            bas_ = std::move(yeni);
            return;
        }
        Dugum* son = bas_.get();
        while (son->sonraki) son = son->sonraki.get();
        son->sonraki = std::move(yeni);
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

    bool paraYatir(Para t, const Tarih& bugun, Tur tur = Tur::Yatirma) {
        if (t <= Para(0)) return false;
        isle(tur, t, t, bugun);
        return true;
    }
    bool paraCek(Para t, const Tarih& bugun, Tur tur = Tur::Cekme) {
        if (t <= Para(0) || !cekilebilirMi(t, bugun)) return false;
        isle(tur, t, Para(0) - t, bugun);
        return true;
    }
    virtual void aySonu(const Tarih& bugun) = 0;
    virtual std::string ozet() const = 0;

protected:
    virtual bool cekilebilirMi(Para t, const Tarih&) const { return t <= bakiye_; }
    void isle(Tur tur, Para tutar, Para degisim, const Tarih& bugun) {
        bakiye_ += degisim;
        gunluk_.ekle({tur, tutar, bakiye_, bugun});
    }
    template <typename T>
    std::string yazi(const std::string& tur, const std::string& etiket, const T& deger) const {
        std::ostringstream os;
        os << "[" << tur << "] " << no_ << "  bakiye " << bakiye_ << "  (" << etiket << " " << deger << ")";
        return os.str();
    }

private:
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
protected:
    bool cekilebilirMi(Para t, const Tarih& bugun) const override { return bugun >= vade_ && t <= bakiye(); }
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
protected:
    bool cekilebilirMi(Para t, const Tarih&) const override { return t <= bakiye() + limit_; }
private:
    Para limit_;
};

class Musteri {
public:
    Musteri(const std::string& ad) : ad_(ad) {}
    std::string ad() const { return ad_; }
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
    Tarih bugun() const { return bugun_; }
    int musteriEkle(const std::string& ad) {
        musteriler_.emplace_back(ad);
        return static_cast<int>(musteriler_.size());  // müşteri numarası
    }
    bool musteriVar(int no) const { return no >= 1 && no <= static_cast<int>(musteriler_.size()); }
    Musteri& musteri(int no) { return musteriler_.at(no - 1); }
    std::string yeniNo() const { return "TR" + std::to_string(10001 + hesaplar_.size()).substr(1); }  // TR0001
    void hesapEkle(std::shared_ptr<Hesap> h, int musteriNo) {
        musteri(musteriNo).hesapBagla(h);
        hesaplar_.push_back(h);
    }
    std::shared_ptr<Hesap> bul(const std::string& no) const {
        for (const auto& h : hesaplar_)
            if (h->no() == no) return h;
        return nullptr;
    }
    bool ortakEkle(const std::string& no, int musteriNo) {
        auto h = bul(no);
        if (!h || !musteriVar(musteriNo) || musteri(musteriNo).sahipMi(no)) return false;
        musteri(musteriNo).hesapBagla(h);
        return true;
    }
    std::string sahipler(const std::string& no) const {
        std::string adlar;
        for (const auto& m : musteriler_)
            if (m.sahipMi(no)) adlar += (adlar.empty() ? "" : ", ") + m.ad();
        return adlar;
    }
    // Önce çekiyoruz: çekilemezse hiçbir şey değişmiyor
    bool havale(const std::string& kaynakNo, const std::string& hedefNo, Para t) {
        auto kaynak = bul(kaynakNo), hedef = bul(hedefNo);
        if (!kaynak || !hedef || kaynak == hedef) return false;
        if (!kaynak->paraCek(t, bugun_, Tur::HavaleGiden)) return false;
        return hedef->paraYatir(t, bugun_, Tur::HavaleGelen);
    }
    std::size_t aySonunuIslet() {
        bugun_.ay = bugun_.ay % 12 + 1;
        if (bugun_.ay == 1) ++bugun_.yil;
        bugun_.gun = sonGun(bugun_.yil, bugun_.ay);
        for (auto& h : hesaplar_) h->aySonu(bugun_);
        return hesaplar_.size();
    }
    bool ornekVeri() {
        if (!musteriler_.empty()) return false;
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
        return true;
    }
private:
    Tarih bugun_;
    std::vector<std::shared_ptr<Hesap>> hesaplar_;
    std::vector<Musteri> musteriler_;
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
    if (!b.musteriVar(m)) {
        std::cout << "Müşteri yok.\n";
        return;
    }
    int tur = oku<int>("1 Vadesiz, 2 Vadeli, 3 Kredi kartı: ");
    std::string no = b.yeniNo();
    if (tur == 1) {
        b.hesapEkle(std::make_shared<VadesizHesap>(no, paraOku("Ek hesap limiti: ")), m);
    } else if (tur == 2) {
        Para tutar = paraOku("Yatırılacak tutar: ");
        Tarih vade = oku<Tarih>("Vade (yıl ay gün): ");
        auto h = std::make_shared<VadeliHesap>(no, vade, oku<double>("Yıllık faiz (%): "));
        h->paraYatir(tutar, b.bugun());
        b.hesapEkle(h, m);
    } else if (tur == 3) {
        b.hesapEkle(std::make_shared<KrediKartiHesabi>(no, paraOku("Kart limiti: ")), m);
    } else {
        std::cout << "Böyle bir tür yok.\n";
        return;
    }
    std::cout << "Açıldı: " << *b.bul(no) << '\n';
}

std::shared_ptr<Hesap> hesapSor(Banka& b) {
    auto h = b.bul(satirOku("Hesap no: "));
    if (!h) std::cout << "Hesap bulunamadı.\n";
    return h;
}

int main() {
#ifdef _WIN32
    std::system("chcp 65001 > nul < nul");  // Türkçe harfler için
#endif
    Banka b;
    while (true) {
        std::cout << "\n====== KumbaraBank ====== (tarih: " << b.bugun() << ")\n"
                  << "1) Müşteri ekle  2) Hesap aç   3) Ortak ekle       4) Para yatır   5) Para çek\n"
                  << "6) Havale        7) Özet       8) Ay sonunu işlet  9) Örnek veri   0) Çıkış\n";
        int secim = oku<int>("Seçiminiz: ");
        if (secim == 0) break;
        if (secim == 1) {
            int no = b.musteriEkle(satirOku("Ad soyad: "));
            std::cout << "Müşteri no: " << no << '\n';
        } else if (secim == 2) {
            hesapAc(b);
        } else if (secim == 3) {
            std::string no = satirOku("Hesap no: ");
            bool oldu = b.ortakEkle(no, oku<int>("Müşteri no: "));
            std::cout << (oldu ? "Ortak eklendi.\n" : "Eklenemedi.\n");
        } else if (secim == 4 || secim == 5) {
            if (auto h = hesapSor(b)) {
                Para t = paraOku("Tutar (TL): ");
                bool oldu = secim == 4 ? h->paraYatir(t, b.bugun()) : h->paraCek(t, b.bugun());
                std::cout << (oldu ? "Tamam: " : "Olmadı (tutar, bakiye, limit ya da vade uygun değil): ") << *h << '\n';
            }
        } else if (secim == 6) {
            std::string kaynak = satirOku("Kaynak hesap no: "), hedef = satirOku("Hedef hesap no: ");
            bool oldu = b.havale(kaynak, hedef, paraOku("Tutar (TL): "));
            std::cout << (oldu ? "Havale yapıldı.\n" : "Havale yapılamadı, bakiyeler değişmedi.\n");
        } else if (secim == 7) {
            if (auto h = hesapSor(b)) {
                std::cout << *h << "\nSahipler: " << b.sahipler(h->no()) << "\nSon işlemler:\n";
                for (const auto& i : h->gunluk()) std::cout << "  " << i << '\n';
            }
        } else if (secim == 8) {
            std::size_t adet = b.aySonunuIslet();
            std::cout << "Ay sonu işlendi (" << b.bugun() << "), " << adet << " hesap.\n";
        } else if (secim == 9) {
            std::cout << (b.ornekVeri() ? "Örnek veri yüklendi.\n" : "Banka boş değil.\n");
        }
    }
}
#endif
