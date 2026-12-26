// assert'ler her derlemede çalışsın
#undef NDEBUG
#include <cassert>

#define TEST_MODU   // main.cpp'nin menüsü gelmesin, sadece sınıflar gelsin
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
    const Tarih bugun;   // 2026-11-30

    // Para ve tarih
    assert((Para(1250) * 3).metin() == "37,50 TL");
    assert(3 * Para(5) == Para(15));
    assert(Para(-50).metin() == "-0,50 TL");
    assert(Para(100000).yuzde(1.5).metin() == "15,00 TL");
    assert((bugun.sonrakiAySonu() == Tarih{2026, 12, 31}));

    // Günlük: 3 yer var, 5 kayıt ekleyince son üçü kalır
    SinirliGunluk<int> g(3);
    for (int i = 1; i <= 5; ++i) g.ekle(i);
    int beklenen = 3;
    for (int x : g) assert(x == beklenen++);
    assert(beklenen == 6);

    // Vadesiz: 200 TL var, 1000 TL ek hesap
    static_assert(!std::is_copy_constructible_v<VadesizHesap>);
    VadesizHesap v("TR1", Para(100000));
    v.paraYatir(Para(20000), bugun);
    assert(hataVerir<YetersizBakiye>([&] { v.paraCek(Para(130000), bugun); }));
    v.paraCek(Para(110000), bugun);
    assert(v.bakiye() == Para(-90000));
    assert(hataVerir<BankaHatasi>([&] { v.paraYatir(Para(0), bugun); }));

    // Vadeli: vade dolmadan çekilemez, faiz işler
    VadeliHesap vd("TR2", {2026, 12, 31}, 30);
    vd.paraYatir(Para(1000000), bugun);
    assert(hataVerir<VadeDolmadi>([&] { vd.paraCek(Para(100), bugun); }));
    vd.aySonu({2026, 12, 31});
    assert(vd.bakiye() == Para(1025000));
    vd.aySonu({2027, 1, 31});   // vade geçti, faiz yok
    assert(vd.bakiye() == Para(1025000));

    // Ortak hesap: tek nesne, 4 sahip (bu değişken, banka, iki müşteri)
    Banka b;
    int ayse = b.musteriEkle("Ayşe"), mehmet = b.musteriEkle("Mehmet");
    auto ortak = std::make_shared<VadesizHesap>("TR0001", Para(0));
    b.hesapEkle(ortak, ayse);
    b.ortakEkle("TR0001", mehmet);
    assert(ortak.use_count() == 4);
    b.musteri(ayse).hesap(0).paraYatir(Para(200000), bugun);
    assert(b.musteri(mehmet).hesap(0).bakiye() == Para(200000));

    // Havale: hata olursa iki bakiye de aynı kalır
    b.hesapEkle(std::make_shared<VadesizHesap>("TR0002", Para(0)), mehmet);
    assert(hataVerir<YetersizBakiye>([&] { b.havale("TR0001", "TR0002", Para(999999)); }));
    assert(hataVerir<HesapBulunamadi>([&] { b.havale("TR0001", "YOK", Para(100)); }));
    assert(hataVerir<BankaHatasi>([&] { b.havale("TR0001", "TR0001", Para(100)); }));
    assert(hataVerir<BankaHatasi>([&] { b.havale("TR0001", "TR0002", Para(-100)); }));
    assert(b.hesap("TR0001").bakiye() == Para(200000));
    assert(b.hesap("TR0002").bakiye() == Para(0));
    b.havale("TR0001", "TR0002", Para(50000));
    assert(b.hesap("TR0002").bakiye() == Para(50000));

    // Örnek veri, ay sonu ve raporlar
    Banka o;
    o.ornekVeri();
    assert(o.enBuyukIslemler(10).size() == 4);
    assert(o.enBuyukIslemler(1)[0].islem.tutar == Para(1000000));
    assert(o.aySonunuIslet() == 3);
    assert(o.hesap("TR0001").bakiye() == Para(124500));
    assert(o.hesap("TR0002").bakiye() == Para(1025000));
    assert(o.hesap("TR0003").bakiye() == Para(-83200));
    assert(o.toplamMevduat() == Para(1149500));
    assert(o.eksiBakiyeliler().size() == 1);
    assert(o.bakiyeyeGoreSirali()[0]->no() == "TR0002");
    assert((o.musteriDizini() == std::vector<int>{1, 3, 2}));   // Ayşe, Çiğdem, Mehmet

    // Sınır durumları
    assert(Banka().enBuyukIslemler(10).empty());
    assert(Banka().musteriDizini().empty());
    SinirliGunluk<int> tek(1);
    tek.ekle(1);
    tek.ekle(2);
    assert(tek.boyut() == 1);
    for (int x : tek) assert(x == 2);
    assert((Tarih{2026, 12, 31}.sonrakiAySonu() == Tarih{2027, 1, 31}));
    assert(gunSayisi(2028, 2) == 29 && gunSayisi(2100, 2) == 28);

    std::cout << "Tüm testler geçti\n";
}
