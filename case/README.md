# Clockpit+ na biurko

Obudowa z PETG na jedną matrycę RGB 64×64 P2.5, Raspberry Pi Zero 2 W i RGB Matrix Bonnet. Wymiary zewnętrzne skręconego korpusu wynoszą **182 × 182 × 83 mm**. Dwie osobne podstawki pochylają panel do tyłu o 8°. Przód pozostaje otwarty na całej szerokości matrycy. W środku jest 60 mm od oparcia panelu do pokrywy.

![Wizualizacja obudowy z klatką modułu Czarna dziura](clockpit.png)

To wizualizacja z plików bryłowych. Projekt przeszedł cyfrowe sprawdzenie złożenia i cięcie w Bambu Studio. Pierwszy fizyczny wydruk i dopasowanie do konkretnego panelu S2 pozostają do sprawdzenia.

## Najpierw próbka

**Zacznij od [00-fit.3mf](bambu/00-fit.3mf).** Przyjąłem szerokość i wysokość 160 mm oraz grubość referencyjną 17,6 mm na podstawie [porównywalnego panelu Adafruit 3649](https://www.adafruit.com/product/3649). Wersje S2 mogą różnić się tylną ramką i złączami. Projekt nie wymaga zgodności z rozstawem śrub matrycy. Rozstaw pod Raspberry Pi wynosi 58 × 23 mm zgodnie z [rysunkiem Zero 2 W](https://datasheets.raspberrypi.com/rpizero2/raspberry-pi-zero-2-w-mechanical-drawing.pdf).

1. Przymierz próbkę do dwóch przeciwległych boków od strony tylnej ramki, następnie obróć ją o 90° i powtórz. Zachowaj odstęp od diod i elementów PCB. Jeśli cokolwiek przeszkadza, użyj suwmiarki. Prześwit próbki wynosi 161,6 mm, co daje nominalnie 0,8 mm luzu z każdej strony.
2. Zmierz odległość od płaszczyzny oparcia tylnej ramki do najwyższej diody. Z taśmą montażową powinna zmieścić się w 19,8 mm. Sprawdź, czy na tylnym obwodzie są płaskie fragmenty ramki pod taśmę szerokości 5–6 mm. Otwór pod elektronikę ma 146,4 × 146,4 mm. Sprawdź, czy złącza i podzespoły mieszczą się w tym obrysie.
3. Przymierz wkręt do mniejszego otworu próbki (Ø2,5 mm). Większy (Ø3,6 mm) odpowiada otworowi w pokrywie. Jeżeli wymiar nie pasuje, skoryguj model przed drukiem korpusu. Nie skaluj całego zestawu, bo zmieni się rozstaw otworów Pi.

## Pliki i czas druku

Otwórz wybrany plik w Bambu Studio jako projekt. Ustawienia to **P2S, dysza 0,4 mm, Generic PETG, Textured PEI, warstwa 0,20 mm, 4 obrysy, 15% wypełnienia, bez podpór**. Sprawdź zgodność z założoną płytą i swoim filamentem. Każdy projekt ma już orientację do druku i zawiera dokładnie jedną płytę. Temperatury dobierz do zaleceń producenta swojej szpuli.

| Projekt | Orientacja i liczba części | PETG | Czas |
| --- | --- | ---: | ---: |
| [00-fit](bambu/00-fit.3mf) | Próbka na płaskim boku | 7,5 g | 21 min |
| [01-body](bambu/01-body.3mf) | Korpus tylną krawędzią do stołu | 279,6 g | 6 h 39 min |
| [02-back](bambu/02-back.3mf) | Pokrywa słupkami do góry | 72,0 g | 2 h 17 min |
| [03-feet](bambu/03-feet.3mf) | Dwie podstawki na boku | 27,7 g | 51 min |
| **Komplet bez próbki** | **Trzy płyty** | **379,3 g** | **9 h 47 min** |

Czasy i masy są szacunkami z Bambu Studio 02.09.02.65 po ponownym otwarciu i pocięciu każdego projektu. Samą podstawkę można dodrukować z [03-foot.3mf](bambu/03-foot.3mf). Pliki [STL i STEP](parts/) zawierają też pojedyncze części. [Złożenie STEP](assembly.step) pokazuje położenie stopek i referencyjne bryły elektroniki. Przewody i wtyczki trzeba przymierzyć oddzielnie.

## Montaż

Przygotuj cztery krótkie wkręty do tworzywa około 3 × 12 mm, cztery śruby M2,5 × 14 mm z niskimi nakrętkami, izolacyjne podkładki, cienką dwustronną taśmę montażową do tworzyw (około 1 mm) i opaskę kablową do 2,5 mm szerokości. Długość śrub Pi zależy od zastosowanego zestawu dystansów i przestrzeni pod Bonnetem. Stojak jest przeznaczony do ustawienia na biurku.

1. Zamknij system Pi. Odłącz zasilanie i USB przed montażem. Zrób próbne złożenie bez klejenia i sprawdź przestrzeń na wtyczki.
2. Przymocuj Pi do czterech słupków 6 mm na wewnętrznej stronie pokrywy. Śruby przechodzą od zewnątrz przez pokrywę i słupki. Zostaw prześwit między metalowymi elementami a płytkami. Bonnet ma być zwrócony do matrycy. Jeśli zabraknie miejsca pod płytką, użyj odpowiednich dystansów typu żeński–żeński zamiast nakrętek.
3. Przełóż wtyk zasilania przez bliższy otwór 20 × 31 mm i odciąż przewód opaską przez sąsiednie szczeliny. Poprowadź taśmę HUB75 do wejścia panelu i przewód zasilający bez zagięć pod naciskiem. Sprawdź połączenia według [instrukcji Bonnetu](https://learn.adafruit.com/adafruit-rgb-matrix-bonnet-for-raspberry-pi/pinouts).
4. Przymocuj matrycę od frontu do półki obwodowej odcinkami taśmy na płaskiej ramce. Nie naklejaj taśmy na elementy elektroniczne ani na diody. Dociśnij wyłącznie krawędzie ramki. Osadź panel centralnie. Jeśli brakuje płaskiego podparcia, wstrzymaj klejenie i dopasuj geometrię półki.
5. Przykręć tył ręcznie w czterech narożnikach. Sprawdź, czy obudowa zamyka się bez dociskania elektroniki i czy nic nie blokuje otworów wentylacyjnych. Ustaw środki podstawek około 57 mm na lewo i prawo od środka, niższym ogranicznikiem w stronę ekranu. Po uruchomieniu sprawdź temperaturę w Device stats.

![Tył obudowy z wentylacją, otworami na wtyk i mocowaniem Pi](rear.png)

## Zmiana wymiarów i weryfikacja

[model.py](model.py) zawiera parametry w milimetrach. Zmieniaj przede wszystkim `PANEL`, `GAP`, `DEPTH`, `LEDGE` i `SEAT`. Przy innej grubości matrycy zmień też grubość bryły referencyjnej w funkcji `assembly`. Uruchomienie skryptu nadpisuje pliki części i złożenia. Skrypt sprawdza poprawność brył, szczelność siatek i brak kolizji w nominalnym złożeniu.

```sh
python -m pip install cadquery==2.8.0 trimesh==5.2.6
python model.py
```

W Windows skrypt [slice_p2s.py](slice_p2s.py) używa lokalnej instalacji Bambu Studio. Tworzy edytowalny plik 3MF, ponownie go otwiera, wykonuje cięcie kontrolne i zapisuje pomiary w JSON. Nie wysyła wydruku na drukarkę.

```powershell
foreach ($file in Get-ChildItem -LiteralPath parts -Filter '*.stl') {
    python slice_p2s.py $file.FullName -o bambu --walls 4 --infill 15
}
```
