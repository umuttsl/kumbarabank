# KumbaraBank

KTÜ Yazılım Geliştirme I (BILB2001), 2026-2027 Güz dönem projesi (Proje 3).

Küçük bir banka programı. Müşteri ekleyip hesap açıyorsunuz, para yatırıp çekiyorsunuz, havale yapıyorsunuz. Vadesiz, vadeli ve kredi kartı hesaplarının kuralları farklı. Bir hesabı iki müşteri ortak kullanabiliyor.

## Ekip

| Üye | Öğrenci no | Baktığı kısım |
|---|---|---|
| Umut Sarıarslan | 453736 | Para, Tarih, Kuyruk, günlük, hash tablosu, öbek, dosya, testler |
| Umud Elgün | 453755 | Hatalar, hesaplar, ağaç, raporlar, Musteri, Banka, menü |

**Demo videosu:** [docs/demo-video.mp4](https://github.com/umuttsl/kumbarabank/blob/main/docs/demo-video.mp4) (7 dakika, sesli; tarayıcıda oynamazsa indirip açın)

## Nasıl çalıştırılır

CMake 3.20+ ve C++20 derleyicisi gerekiyor. Proje klasöründe:

macOS / Linux:

```sh
cmake -S . -B build && cmake --build build
./build/uygulama
ctest --test-dir build --output-on-failure
```

Windows (MSYS2 UCRT64, PowerShell):

```powershell
cmake -S . -B build
cmake --build build
.\build\uygulama.exe
ctest --test-dir build --output-on-failure
```

## Örnek veri

Menüde **9**'a basınca 3 müşteri ve 3 hesap yükleniyor.

| Hesap | Tür | Sahip | Başlangıç |
|---|---|---|---|
| TR0001 | Vadesiz (ortak) | Ayşe, Mehmet | 1250,00 TL, 1000 TL ek hesap |
| TR0002 | Vadeli | Ayşe | 10000,00 TL, vade 2027-05-01, yıllık %30 |
| TR0003 | Kredi kartı | Çiğdem | 800,00 TL borç, limit 5000,00 TL |

## Yapılan ek puan maddeleri

| Madde | Koddaki yeri | Menü |
|---|---|---|
| E1 Hash tablosu (+3) | `HashTablosu` | hesap arayan her işlem |
| E2 Hata sınıfları, güvenli havale (+4) | `BankaHatasi` ve alt sınıfları, `havale` | 6 |
| E3 En büyük işlemler (+3) | `Obek` | 11 |
| E4 Müşteri dizini (+2) | `AramaAgaci` | 10 |
| E5 Raporlar (+3) | `filtrele`, `topla`, `sirala` | 12 |
| E6 Kaydet ve yükle (+3) | `kaydet`, `yukle` | 13, 14 (`banka.txt`) |

## Dosyalar

```
src/main.cpp      programın tamamı
tests/testler.cpp testler
docs/             rapor.pdf, sinif-diyagrami.png, demo-video.mp4
```

Yapay zekâ kullanımı `docs/rapor.pdf` içinde yazıyor.
