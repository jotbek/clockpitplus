# Instalacja na Raspberry Pi Zero 2 W

Poniższy wariant zakłada istniejący panel Clockpit z HTTPS i logowaniem HTTP Basic. Strona `/` obsługuje Pico W, a `/plus/` trafia wyłącznie do Pi Zero 2 W. Każde urządzenie ma własne ustawienia i API. W przykładach zastąp `clock.example.org` nazwą swojej domeny.

## 1. Przygotowanie Pi

Zbuduj i przetestuj aplikację według [README](../README.md). Zatrzymaj wszystkie inne programy obsługujące matrycę. Sprawdź, czy konto usługi ma dostęp do GPIO i narzędzi Raspberry Pi OS. Skrypt [bonnet-init](../tools/bonnet-init) sprawdza model, użycie linii i tryby wyprowadzeń przed ustawieniem kierunków.

```sh
sudo apt install gpiod raspi-utils-core
gpioinfo --version
id
ls -l /dev/gpiomem
```

Użyj narzędzi gpiod w wersji 2. Utwórz katalog `/etc/clockpitplus` poza repozytorium i umieść w nim plik `panel.env`.

```ini
CLOCKPIT_TOKEN_FILE=/etc/clockpitplus/proxy-key
CLOCKPIT_ORIGIN=https://clock.example.org
```

W pliku `proxy-key` umieść jeden losowy klucz o długości co najmniej 40 znaków, np. 48 losowych bajtów w zapisie szesnastkowym. Przyznaj dostęp do odczytu wyłącznie administratorowi i kontu aplikacji. Przenieś ten sam klucz prywatnym kanałem do konfiguracji nginx. Nie umieszczaj go w adresie URL ani kodzie strony.

W [szablonie usługi](clockpitplus.service.in) zastąp `@USER@` użytkownikiem Pi i `@ROOT@` pełną ścieżką do katalogu projektu bez spacji. Zapisz wynik jako `/etc/systemd/system/clockpitplus.service`. Ustawienia są zapisywane w `/var/lib/clockpitplus/settings.json`. Program wczytuje pliki WWW przy starcie.

## 2. Połączenie lokalne lub zdalne

Jeśli nginx działa na Pi, zmień port w `proxy_pass` w [plus.location](plus.location) na 8080 i pomiń usługę SSH.

Jeśli nginx działa na oddzielnym serwerze, [usługa SSH](clockpitplus-link.service.in) tworzy przekierowanie z adresu zwrotnego serwera `127.0.0.1:8378` do `127.0.0.1:8080` na Pi. Nie wymaga otwierania portów na domowym routerze.

- Na Pi użyj osobnego konta systemowego `clockpitplus-link` z katalogiem `/var/lib/clockpitplus-link`. Umieść tam dedykowany klucz prywatny `tunnel` z prawami 0600 i plik `known_hosts` ze zweryfikowanym kluczem serwera.
- Na serwerze przypisz klucz publiczny do dedykowanego konta SSH. Ogranicz jego uprawnienia do zdalnego przekierowania na `127.0.0.1:8378`. Użyj `AllowTcpForwarding remote`, `PermitListen 127.0.0.1:8378`, `GatewayPorts no` i `MaxSessions 0` w sekcji `Match User` tego konta.
- W szablonie zastąp `@DESTINATION@` wartością w formacie `użytkownik@serwer`. Zainstaluj wynik jako `/etc/systemd/system/clockpitplus-link.service`.

## 3. Panel z wyborem zegara

W kontekście `http` nginx utwórz strefę limitów. Jeżeli nie masz już mapy pochodzenia dla istniejącego Clockpita, dodaj ją raz.

```nginx
limit_req_zone $binary_remote_addr zone=clockpit_plus:1m rate=24r/s;
map "$request_method|$http_origin" $clockpit_origin_allowed {
    default 0;
    "GET|" 1;
    "GET|https://clock.example.org" 1;
    "POST|https://clock.example.org" 1;
}
```

W prywatnym pliku `/etc/nginx/clockpit/plus-key.conf` umieść dyrektywę `proxy_set_header X-Clockpit-Plus-Key KLUCZ;`, podstawiając klucz z Pi. Ogranicz uprawnienia do pliku. Zainstaluj [plus.location](plus.location) w `/etc/nginx/clockpit/`, sprawdź ścieżkę do bazy użytkowników i dołącz plik przez `include /etc/nginx/clockpit/plus.location;` wewnątrz serwera HTTPS. Zachowaj istniejące trasy API Pico.

Aby dodać przełącznik do strony starszego urządzenia, przygotuj jej oddzielną kopię. Katalog `build` powstaje przy kompilacji.

```sh
python3 tools/classic_switch.py ../clockpit/web/index.html build/classic.html
```

Udostępnij wynik jako chronioną stronę główną pod `/`. Nawigacja pozostanie dostępna, gdy Pico jest wyłączone. Zachowaj kopię wcześniejszego HTML i konfiguracji nginx. Sprawdź `nginx -t` przed przeładowaniem.

## 4. Start i kontrola

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now clockpitplus.service
# Tylko przy osobnym serwerze nginx
sudo systemctl enable --now clockpitplus-link.service
journalctl -u clockpitplus.service -n 15
```

Sprawdź, czy bez zalogowania wejście pod `/plus/` i `/plus/api/state` kończy się żądaniem uwierzytelnienia. Po zalogowaniu otwórz oba panele, sprawdź podgląd i zmień moduł. Zapytania modyfikujące stan wymagają zgodnego nagłówka Origin i danych JSON. Uruchomienie `sudo systemctl stop clockpitplus.service` wygasza wyjście.

| Ścieżka w panelu Plus | Wynik |
| --- | --- |
| `GET api/state` | Ustawienia, katalog modułów i pomiary w JSON |
| `GET api/frame` | 12 288 bajtów RGB, kolejno wiersze od góry |
| `GET api/thumb/aurora` | Miniatura wybranej sceny w tym samym formacie |
| `POST api/set` | Zmiana wybranych ustawień, np. `{"id":"terrain","speed":1.25}` |
| `POST api/studio` | Pokaz przez 5–600 s, np. `{"text":"Cześć","color":"#55ddff","duration":15}` |

Po aktualizacji źródeł wykonaj `make -j1 test`, a po powodzeniu `sudo systemctl restart clockpitplus.service`. Konto aplikacji musi mieć prawa do odczytu katalogu projektu i zapisu w katalogu stanu.
