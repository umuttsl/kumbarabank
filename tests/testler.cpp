#undef NDEBUG  // assert her derlemede çalışsın
#include <cassert>

#define TEST_MODU  // main.cpp'nin menüsü gelmesin
#include "../src/main.cpp"

using namespace banka;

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
    assert(b.ortakEkle("TR0001", mehmet));
    assert(ortak.use_count() == 4);  // bu değişken, banka, iki müşteri
    b.musteri(ayse).hesap(0).paraYatir(Para(20000), bugun);
    assert(b.musteri(mehmet).hesap(0).bakiye() == Para(20000));

    assert(!ortak->paraCek(Para(130000), bugun));  // limit yetmez
    assert(ortak->paraCek(Para(110000), bugun));
    assert(ortak->bakiye() == Para(-90000));

    VadeliHesap vd("TR0009", {2026, 12, 31}, 30);
    vd.paraYatir(Para(1000000), bugun);
    assert(!vd.paraCek(Para(100), bugun));  // vade dolmadı
    vd.aySonu({2026, 12, 31});
    assert(vd.bakiye() == Para(1025000));

    b.hesapEkle(std::make_shared<VadesizHesap>("TR0002", Para(0)), mehmet);
    assert(!b.havale("TR0001", "TR0002", Para(999999)));  // yetersiz
    assert(!b.havale("TR0001", "TR0001", Para(100)));     // aynı hesap
    assert(!b.havale("TR0001", "TR0002", Para(-100)));    // eksi tutar
    assert(!b.havale("TR0001", "YOK", Para(100)));
    assert(ortak->bakiye() == Para(-90000));
    assert(b.bul("TR0002")->bakiye() == Para(0));

    Banka o;
    assert(o.ornekVeri());
    assert(o.aySonunuIslet() == 3);
    assert(o.bul("TR0001")->bakiye() == Para(124500));
    assert(o.bul("TR0002")->bakiye() == Para(1025000));
    assert(o.bul("TR0003")->bakiye() == Para(-83200));
    o.aySonunuIslet();  // yıl geçişi
    assert((o.bugun() == Tarih{2027, 1, 31}));

    std::cout << "Tüm testler geçti\n";
}
