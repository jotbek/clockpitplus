# Clockpit+

Zegar i 24 moduły na matrycę RGB 64×64. Silnik C++17 działa na Raspberry Pi Zero 2 W. Telefon służy jako pilot i podgląd na żywo. Panel WWW po polsku i angielsku działa bez usług zewnętrznych. Symulator uruchomisz też na komputerze z Linuksem.

![Czarna dziura, Meduza i Noc nad miastem. Klatki z silnika C++.](docs/showcase.gif)

Do zestawu z Pi Zero 2 W i Bonnetem przygotowałem [obudowę na biurko](case/README.md). W katalogu są projekty Bambu Studio dla P2S i PETG, części STL, złożenie STEP i mała próbka do sprawdzenia wymiarów matrycy.

<a href="case/README.md"><img src="case/clockpit.png" alt="Wizualizacja obudowy z modułem Czarna dziura" width="510"></a>

<img src="docs/aurora-mobile.png" alt="Panel Clockpit+ na telefonie z podglądem zorzy polarnej" width="300">

## Co można wyświetlić

Przeniosłem 18 modułów z [Clockpita dla Pico W](https://github.com/jotbek/clockpit/tree/78124ce669c52797c88773343a757a4cafceb1f4). Sceny korzystają z pełnych 4096 pikseli. Zegar używa czasu systemowego Linuksa ze strefą `Europe/Warsaw` i obsługą zmiany czasu.

| Grupa | Moduły |
| --- | --- |
| Czas i sieć | Zegar, Cykl dnia, Adres sieciowy |
| Ruch i geometria | Tunel 3D, Pulsar 3D, Torus 3D, Spirala, Odbicia, Labirynt, Mandelbrot |
| Światło i symulacje | Ognista plazma, Gra w życie, Cyfrowy deszcz, Kolorowy wir, Lawa, Kominek, Tęcza, Choinka |
| Nowe animacje | Zorza polarna, Lot nad górami, Czarna dziura, Meduza, Noc nad miastem |
| Diagnostyka | Device stats |

W galerii wybierzesz scenę lub zbudujesz pokaz. Możesz zmienić jasność, tempo i obrót, wstrzymać animację, włączyć zegar na tle sceny lub wywołać specjalny efekt w Tunelu i Pulsarze. Pixel Studio wyświetla tekst, rysunki, zdjęcia oraz animacje do czterech klatek. Po upływie ustawionego czasu wraca poprzednia scena.

Interfejs działa w przeglądarce. HTML, CSS i JavaScript znajdują się w [web](web/). Obsługę fizycznych przycisków, wgrywanie skryptów na Pico i osobny symulator Tk zastępują pilot WWW, aktualizacja programu na Linuksie i tryb `--simulate`. Python jest potrzebny do testów HTTP i opcjonalnego przygotowania strony starszego urządzenia.

## Uruchomienie bez matrycy

Na Debianie 13 lub Raspberry Pi OS Trixie zainstaluj zależności i uruchom program w katalogu repozytorium.

```sh
sudo apt install git g++ make pkg-config libcpp-httplib-dev nlohmann-json3-dev libssl-dev python3
git clone https://github.com/jotbek/clockpitplus.git
cd clockpitplus
make -j1
make test
make simulate
```

Otwórz [panel lokalny](http://127.0.0.1:8080/). Ten tryb działa bez GPIO i nasłuchuje tylko na komputerze lokalnym. Zakończ go przez Ctrl+C. Jeśli chcesz zachować ustawienia i użyć innego portu, uruchom program tak.

```sh
mkdir -p .state
./build/clockpitplus --simulate --port 8081 --state .state/settings.json
```

Testy sprawdzają m.in. kompletność scen, zgodność klatek Tunelu, kodowanie HUB75, odtwarzanie, przetwarzanie obrazów, sterowanie, zapis ustawień i uprawnienia API. Kompiluj na urządzeniu docelowym ze względu na `-march=native`. Pojedyncze zadanie kompilacji ogranicza zużycie RAM na Pi Zero 2 W.

## Matryca i instalacja

Sprawdzony zestaw to Pi Zero 2 W, Adafruit RGB Matrix Bonnet i jeden panel P2.5-2020-32S-64x64-S2 ze skanowaniem 1/32 i linią E. Przed podłączeniem sprawdź wersję płytki, połączenie linii E, zasilanie i wejście sygnału według [dokumentacji Adafruit](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi/pinouts). Sterownik używa GPIO 4 dla OE i pozostawia GPIO 18 jako wejście. Pełne przypisanie linii znajdziesz w [hub75_gpio.hpp](src/hub75_gpio.hpp).

W trybie `--display` proces wymaga zgodnego modelu, dostępu do `/dev/gpiomem` i konfiguracji pośrednika HTTPS. [Instrukcja wdrożenia](deploy/README.md) opisuje autostart, prywatne połączenie z serwerem i wybór między dwoma urządzeniami w jednej domenie.

## Jak czytać pomiary

Moduł **Device stats** pokazuje po angielsku dziewięć ekranów na matrycy i w podglądzie telefonu. Przy normalnej szybkości ekran zmienia się co cztery sekundy. W zakładce Pomiary dostępne są też wykresy i eksport CSV. Brak odczytu jest oznaczony jako niedostępny.

- **FPS** mierzy nowe klatki przekazane do wyświetlenia. Cel to 50 kl./s. **Hz** podaje liczbę pełnych przebiegów skanowania matrycy na sekundę. Ten sam obraz może zostać przesłany kilka razy.
- **Czas klatki** obejmuje przygotowanie obrazu i kodowanie danych. Odwrotność tego czasu nie wyznacza liczby klatek widocznych na panelu.
- **Obciążenie** obejmuje CPU, temperaturę, taktowanie, pamięć RAM, pamięć procesu, kartę SD, czas pracy i średnie obciążenie systemu. Dane sieciowe obejmują Wi-Fi, ruch, adres IP i stan synchronizacji zegara.
- **V CORE** pochodzi z [`vcgencmd measure_volts core`](https://www.raspberrypi.com/documentation/computers/os.html#vcgencmd) i opisuje rdzeń procesora. Do pomiaru wejścia 5 V na tym zestawie potrzebny jest zewnętrzny miernik. API zwraca `input_v: null`. Same flagi `get_throttled` nie potwierdzają napięcia na złączu panelu. Zobacz [informacje o zasilaniu Raspberry Pi](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#power-supply).

[Enkoder](src/hub75_frame.hpp) dzieli wiersze na grupy do 80 składowych RGB jednocześnie, stosuje dwie płaszczyzny PWM i przenosi błąd kwantyzacji między przebiegami. [Sterownik](src/panel.cpp) oddziela renderowanie od skanowania. W próbie na Pi Zero 2 W Tunel osiągnął około 50 kl./s i 68 Hz. Pełnoekranowe Tęcza i Kolorowy wir wymagały więcej przesłań na wiersz i osiągnęły około 37–38 kl./s. Limit składowych jest ograniczeniem programowym. Rzeczywisty pobór prądu zależy od sprzętu i wymaga pomiaru.

## Diagnostyka wygaszenia

W zakładce **Pomiary → Wyświetlacz** licznik „Błędy skanowania” pokazuje liczbę odrzuconych przebiegów od startu procesu. Te same informacje udostępnia `api/state` w polach `stats.scan_errors` i `stats.panel_fault`. Podgląd WWW pochodzi z bufora grafiki, więc sam podgląd nie potwierdza świecenia diod.

Jeżeli sterownik wykryje pojedynczy brak wysokiego poziomu CLK przy przesuwaniu danych, wygasza wyjście i odrzuca bieżący skan. Po sprawdzeniu trybu pinów i stabilnego stanu wygaszenia kolejny skan zaczyna od początku. Ponowny błąd w ciągu 5 s, błąd innej linii, nieprawidłowa klatka lub niestabilny stan spoczynkowy blokują wyjście do restartu usługi. Panel WWW pozostaje dostępny i pokazuje ostrzeżenie.

W razie blokady sprawdź `journalctl -b -u clockpitplus -n 40`. Wpis HUB75 podaje fazę skanowania, współrzędne i różnicę między oczekiwanym a odczytanym stanem linii BCM. Przykładowo `xor=00020000` wskazuje GPIO 17 (CLK). Przed sprawdzaniem przewodów zamknij system i odłącz zasilanie. Po usunięciu przyczyny można uruchomić sterownik ponownie poleceniem `sudo systemctl restart clockpitplus`.

## Licencja

[MIT](LICENSE). Projekt bazuje na [jotbek/clockpit](https://github.com/jotbek/clockpit).
