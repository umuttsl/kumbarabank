#undef NDEBUG  // assert her derlemede çalışsın
#include <cassert>

#define TEST_MODU  // main.cpp'nin menüsü gelmesin
#include "../src/main.cpp"

using namespace banka;

// Verilen iş bu hatayı fırlatıyor mu?
template <typename Hata, typename Is>
bool hataVerir(Is is) {
    try {
        is();
    } catch (const Hata&) {
        return true;
    }
    return false;
}

int main() {
    const Tarih bugun;  // 2026-11-30

    assert(3 * Para(1250) == Para(3750));
    assert(Para(-50).metin() == "-0,50 TL");
    assert(Para(100000).yuzde(1.5).metin() == "15,00 TL");

    SinirliGunluk<int> g(3);  // son 3 kayıt kalmalı
    for (int i = 1; i <= 5; ++i) g.ekle(i);
    int beklenen = 3;
    for (int x : g) assert(x == beklenen++);
    assert(beklenen == 6);

    Banka b;
    int ayse = b.musteriEkle("Ayşe"), mehmet = b.musteriEkle("Mehmet");
    auto ortak = std::make_shared<VadesizHesap>("TR0001", Para(100000));
    b.hesapEkle(ortak, ayse);
    b.ortakEkle("TR0001", mehmet);
    assert(ortak.use_count() == 4);  // bu değişken, banka, iki müşteri
    b.musteri(ayse).hesap(0).paraYatir(Para(20000), bugun);
    assert(b.musteri(mehmet).hesap(0).bakiye() == Para(20000));

    assert(hataVerir<YetersizBakiye>([&] { ortak->paraCek(Para(130000), bugun); }));
    ortak->paraCek(Para(110000), bugun);
    assert(ortak->bakiye() == Para(-90000));

    VadeliHesap vd("TR0009", {2026, 12, 31}, 30);
    vd.paraYatir(Para(1000000), bugun);
    assert(hataVerir<VadeDolmadi>([&] { vd.paraCek(Para(100), bugun); }));
    vd.aySonu({2026, 12, 31});
    assert(vd.bakiye() == Para(1025000));

    // E2: havalede hata olursa iki bakiye de aynı kalır
    b.hesapEkle(std::make_shared<VadesizHesap>("TR0002", Para(0)), mehmet);
    assert(hataVerir<YetersizBakiye>([&] { b.havale("TR0001", "TR0002", Para(999999)); }));
    assert(hataVerir<HesapBulunamadi>([&] { b.havale("TR0001", "YOK", Para(100)); }));
    assert(hataVerir<BankaHatasi>([&] { b.havale("TR0001", "TR0001", Para(100)); }));
    assert(hataVerir<BankaHatasi>([&] { b.havale("TR0001", "TR0002", Para(-100)); }));
    assert(ortak->bakiye() == Para(-90000));
    assert(b.hesap("TR0002")->bakiye() == Para(0));

    Banka o;
    o.ornekVeri();
    assert(o.aySonunuIslet() == 3);
    assert(o.hesap("TR0001")->bakiye() == Para(124500));
    assert(o.hesap("TR0002")->bakiye() == Para(1025000));
    assert(o.hesap("TR0003")->bakiye() == Para(-83200));

    // E3, E4, E5
    assert(o.enBuyukIslemler(10).size() == 7);
    assert(o.enBuyukIslemler(1)[0].first == Para(1000000));
    assert((o.musteriDizini() == std::vector<std::string>{"Ayşe Yılmaz", "Çiğdem Demir", "Mehmet Kaya"}));
    assert(o.eksiBakiyeliler().size() == 1);
    assert(o.toplamMevduat() == Para(1149500));
    assert(o.bakiyeyeGoreSirali()[0]->no() == "TR0002");

    // E6: kaydet, yükle, tekrar kaydedince aynı yazı çıkmalı
    std::stringstream ilk, ikinci;
    o.kaydet(ilk);
    Banka y;
    y.yukle(ilk);
    y.kaydet(ikinci);
    assert(ikinci.str() == ilk.str());
    assert(&y.musteri(1).hesap(0) == &y.musteri(2).hesap(0));  // ortak hesap tek nesne kaldı
    std::stringstream bozuk("V TR0001 abc");
    assert(hataVerir<BankaHatasi>([&] { y.yukle(bozuk); }));
    assert(y.hesap("TR0001")->bakiye() == Para(124500));

    // Sınır durumları
    assert(Banka().enBuyukIslemler(10).empty());
    assert(Banka().musteriDizini().empty());
    o.aySonunuIslet();  // yıl geçişi
    assert((o.bugun() == Tarih{2027, 1, 31}));

    std::cout << "Tüm testler geçti\n";
}
