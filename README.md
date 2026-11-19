# Warriors

Agentowy demonstrator walki dwóch oddziałów piechoty w ciągłej przestrzeni 2D.
C++20 i EnTT przechowują żołnierzy oraz agentów oddziałów. Python uruchamia
serie eksperymentów i przygotowuje odtwarzanie trajektorii. Założenia i zakres:
[model pierwszej symulacji](docs/pierwsza-symulacja-model.md).
[Raport implementacji i 600 przebiegów](docs/pierwsza-symulacja-implementacja.md)
zawiera wyniki oraz ograniczenia, w tym wrażliwość wariantu bocznego na krok czasu.

## Budowanie, uruchamianie i testy

Potrzebujesz kompilatora C++20 i `uv`. CMake (3.28+) i Ninja instaluje środowisko:

```bash
uv sync --locked
uv run --locked python tools/dev.py build --config Release
uv run --locked python tools/dev.py test --config Release
uv run --locked python tools/dev.py run --config Release --scenario scenarios/open.json --output outputs/open
```

`run` również buduje program. Katalog wyników musi być pusty lub nie istnieć;
przy kolejnych eksperymentach podaj nowy `--output`. Można uruchomić sam silnik:

```bash
build/release/warriors scenarios/trench.json outputs/trench
build/release/warriors scenarios/flank.json outputs/flank
uv run python analysis/replay.py outputs/open
```

Otwórz wygenerowany `outputs/open/replay.html` w przeglądarce. Suwak wybiera czas,
a przycisk odtwarza kolejne próbki. Szary oznacza wyłączenie z walki (ranny lub
zabity), pomarańczowy — ucieczkę. Kierunek kreski pokazuje orientację żołnierza.

Pierwsza konfiguracja wymaga sieci. Zachowano mechanizm CMake FetchContent
z pierwotnego silnika: EnTT `v4.0.0`, nlohmann/json `v3.11.3` z sumą SHA-256.
Integracja Conana opisana w propozycji modelu pozostaje kolejnym zadaniem;
nie jest wymagana do uruchomienia tej wersji.

## Scenariusze i mechaniki

- `open.json`: frontalne starcie dwóch oddziałów po 100 ludzi.
- `trench.json`: ten sam układ z nieprzekraczalnym rowem i przejściem szerokości 6 m.
- `flank.json`: jeden oddział utrzymuje pozycję, drugi podchodzi od boku.
  Samo ustawienie nie nadaje bonusu do trafienia. Zagrożenie boczne jest
  liczone z lokalnego kontaktu względem aktualnej orientacji żołnierza.

Każdy scenariusz określa ziarno, krok, czas, geometrię, oddziały, profil
żołnierza i rozkazy. `parameter_metadata` opisuje liczbowe parametry przez
ścieżki JSON, jednostki, pochodzenie i robocze zakresy do analizy wrażliwości.
To założenia demonstratora, a nie historyczna kalibracja Dary. Pole metadanych
jest informacyjne; po ręcznej zmianie parametrów trzeba aktualizować je również.

Rozkazy: `Hold`, `MoveTo`, `Engage`, `Withdraw`. `time` jest najwcześniejszym
momentem wydania; `command_delay` opóźnia dostarczenie. Opcjonalne
`"trigger": "enemy_visible"` czeka dodatkowo na lokalną obserwację wroga przez
żołnierza oddziału. Domyślne `"trigger": "time"` realizuje plan czasowy.
Wystawcę zapisuje opcjonalne pole `issuer` (domyślnie -1: plan armii).
Rozkazy trafiają do całego oddziału jednocześnie; osobne opóźnienia do każdego
żołnierza nie są modelowane. Czasy zaokrąglają się do następnego kroku.

Żołnierze zachowują puste miejsca po stratach. Ruch punktu formacji jest
ograniczony, a żołnierze dążą do swoich miejsc i lokalnie reagują na przeciwnika.
Siatka przestrzenna ogranicza wyszukiwanie sąsiadów. Marsz rozstrzygany jest
w kolejności tasowanej generatorem ziarna; sprawdzany jest cały odcinek ruchu.
Ludzie nie nakładają się i nie przenikają przez szeregi ani rów. Wyłączeni
z walki nie zajmują miejsca fizycznego — ciała nie są przeszkodami tej wersji.

Ataki wymagają aktywnego celu w zasięgu i łuku broni, wolnej linii oraz
zakończonego czasu oczekiwania. Wyniki nakładane są jednocześnie. Prawdopodobieństwo
dotyczy próby, nie kroku czasu. Zmęczenie obniża szybkość i skuteczność.
Morale uwzględnia jednorazowe lokalne straty, wsparcie, zmęczenie, flankę i widok
uciekających. Panika ma osobne progi wejścia/powrotu oraz czas bezpieczeństwa.
Uporządkowany odwrót jest odrębnym zachowaniem. Punkt zbiórki działa jako wyjście
w promieniu 1,5 m dla uciekających i wycofujących się.

## Plansza 2D i dwa poziomy agentów

Plansza ma rozmiar `map.width` × `map.height` w metrach. Lista
`map.obstacles` pozwala umieszczać wiele ścian (`wall`) i rowów (`trench`):

```json
"map": {
  "width": 100,
  "height": 80,
  "obstacles": [
    {"type": "wall", "x": 48, "y": 10, "width": 2, "height": 27},
    {"type": "trench", "x": 58, "y": 22, "width": 3, "height": 12}
  ]
}
```

`x`, `y` wskazują narożnik prostokąta; wymiary muszą być dodatnie, a cały
prostokąt mieścić się na planszy. Przerwy między prostokątami tworzą bramy
i przejścia. Oba typy blokują ruch, obserwację i ataki; rów nie jest obecnie
terenem, do którego można wejść, a ściany nie można zniszczyć. Promień ciała
jest uwzględniany przy sprawdzaniu całego odcinka ruchu. Graf widoczności
narożników wyznacza trasę wokół wielu przeszkód; bez dostępnej trasy agent
czeka. Nakładające się prostokąty mogą ograniczać kompletność tego planera.
Dla bardzo rozbudowanych map potrzebna będzie optymalizacja/cache grafu.
Stary zapis `map.trench` nadal działa; może też współistnieć z listą przeszkód.
Metryka `gap_crossings` dotyczy wyłącznie starego `map.trench`.

Hierarchia ma dwa poziomy:

- **Żołnierz (`Soldier`)**: własna pozycja, obserwacja, zamiar ruchu/cel,
  walka, morale i zmęczenie; posiada odnośnik do jednostki nadrzędnej.
- **Jednostka (`Unit`)**: osobna encja EnTT z listą żołnierzy, rozkazem,
  punktem formacji, meldunkiem i zbiorczymi statystykami. Na podstawie rozkazu,
  okresowego meldunku i kontaktów swoich członków decyduje o ruchu formacji;
  żołnierze indywidualnie realizują ten zamiar i reagują na otoczenie.

Jednostka reprezentuje cały oddział, a nie dodatkowego fizycznego żołnierza.
Przynależność jest dwukierunkowa i sprawdzana po każdym kroku symulacji.
Przykładowa plansza: `scenarios/terrain.json`.

## Różne rodzaje wojsk

Scenariusz może definiować nazwane `profiles` i wybierać je przez
`units[].profile`. Każdy agent ma własne atrybuty ruchu, rozmiaru, obserwacji,
morale i zmęczenia. Niezależne zdolności `melee`, `ranged` oraz `mounted`
pozwalają zestawiać piechotę, strzelców, kawalerię i konnych strzelców.
Ostrzał uwzględnia amunicję, czas między strzałami, dystans i linię ataku;
jazda ma przyspieszenie, ograniczony obrót i bonus szarży. Dotychczasowe
scenariusze bez nazwanych profili nadal korzystają z domyślnej piechoty.

[Opis API C++ i formatu JSON](docs/api-agentow.md) zawiera przykłady,
walidację i ograniczenia mechanik. Pełny przykład: `scenarios/combined_arms.json`.
Fabryki `create_agent` i `create_unit` są dostępne w bibliotece `warriors_agents`.

## Próba Kokenhausen (1601)

`scenarios/kokenhausen.json` zawiera schematyczny pilotaż z 813 agentami:
trzy grupy jazdy Rzeczypospolitej, szwedzkie skrzydła rajtarów, piechotę
oraz uproszczone działa. `kokenhausen_full.json` zwiększa skład do 8126 agentów,
a `kokenhausen_skirmish.json` zmienia wyłącznie zachowanie dystansowe rajtarów.
Generator: `tools/kokenhausen.py`. Model inspirują prace Marcina Wańka (2014),
ale nie odtwarza wszystkich mechanik Petro. Parametry, geometria i rozkazy
są roboczymi założeniami. [Źródła, ograniczenia i wyniki](docs/kokenhausen.md).

```bash
uv run --locked python tools/dev.py run --config Release --scenario scenarios/kokenhausen.json --output outputs/kokenhausen/new-demo
uv run python analysis/replay.py outputs/kokenhausen/new-demo
```

## Wyniki i eksperymenty

Każdy przebieg zapisuje:

| Plik | Zawartość |
| --- | --- |
| `scenario.json` | Kopia wejścia wraz z ziarnem i metadanymi parametrów |
| `summary.json` | Czas, powód zakończenia, wynik lub brak rozstrzygnięcia, bilans, czas kontaktu/załamania, przejścia przez rów, wersja i konfiguracja kompilacji |
| `units.csv` | Aktywni, wyłączeni, opuszczający pole, uciekający (podzbiór aktywnych), morale, zmęczenie, środek i błąd formacji |
| `events.csv` | Wydanie/dostarczenie rozkazu, próby ataku, wyłączenia, ucieczki, powroty, wyjścia i składniki zmian morale |
| `trajectory.csv` | Opcjonalne próbki wszystkich żołnierzy |

`first_contact` jest czasem pierwszej legalnej próby ataku wręcz lub dystansowego; nie jest czasem
pierwszego dostrzeżenia wroga ani zetknięcia promieni ciał.

Przekroczenie `break_fraction` przez udział wyłączonych, opuszczających pole i
uciekających zapisuje metrykę załamania, ale nie wymusza zachowania oddziału.
Wynik ma zwycięzcę tylko wtedy, gdy żołnierze zdolni do działania i nieuciekający
pozostali po jednej stronie. Limit czasu może dać brak rozstrzygnięcia.
`gap_crossings` liczy pierwsze przejście każdego żołnierza na przeciwną stronę,
a nie każde kolejne przekroczenie. `trajectory: false` wyłącza trajektorie;
`diagnostics: false` wyłącza szczegółowe zdarzenia składników morale.

Serie na tych samych ziarnach (domyślnie 100 dla każdego wariantu i kroku):

```bash
uv run python analysis/experiments.py --output outputs/pilot --runs 100 --jobs 4
```

`--dt 0.1 0.05` porównuje dyskretyzację. `--jobs` ustala liczbę równoległych
procesów, a `--resume` wznawia tę samą serię, zachowując ukończone przebiegi. Kopia użytej binarki i jej SHA-256 w `manifest.json` chronią przed mieszaniem
wyników różnych wersji przy wznawianiu. Wynik to surowe przebiegi,
`results.csv` i `aggregate.json`: rozkład strat, brak rozstrzygnięcia i przedział
Wilsona 95% dla częstości zwycięstwa strony 0. Przedziały te nie są oceną
historycznej poprawności modelu. Pełne przebiegi umożliwiają dalszą analizę.

## Weryfikacja i ograniczenia

CTest uruchamia testy Python bez dodatkowych pakietów. Sprawdzają powtarzalność,
bilans agentów, marsz i limit prędkości, rów i przejście, kolizje 200 ludzi,
opóźnienie i warunkowanie rozkazów, brak ataków poza zasięgiem i przez własny
szereg, jednoczesne wyłączenia, ucieczkę/odwrót, poprawność wejścia oraz marsz
i czasy oczekiwania między atakami z krokami 0,1 i 0,05 s. Są też testy
powrotu z paniki, końca odwrotu, rzeczywistego kierunku zagrożenia z flanki,
jednorazowego szoku po stracie oraz seria 100 symetrycznych pojedynków. Silnik po każdym kroku sprawdza geometrię i zakresy stanów.

To demonstrator mechanik, nie zwalidowany model historyczny. Nawigacja łączy planowanie trasy wokół prostokątnych przeszkód z lokalnym
rozstrzyganiem kolizji; w tłoku możliwe są zatory
oraz słabe utrzymywanie formacji. Brak automatycznego przeformowania, fizyki ciał, balistyki pocisków i wodza.
Jazda i ostrzał mają uproszczone mechaniki opisane w dokumentacji API. Obserwacja jest kołowa; rów przesłania obserwację,
ale ludzie nie przesłaniają wzroku. Obrót ma ograniczoną szybkość; ruch może
odbywać się bokiem. Dowódca korzysta z okresowego meldunku własnego oddziału
oraz lokalnego kontaktu, nie zna globalnego stanu wroga. Profil wybierany jest dla każdego oddziału i może łączyć kilka zdolności. Parametry wymagają analizy wrażliwości i kalibracji;
seria wyników nie zastępuje walidacji historycznej. Powtarzalność dotyczy tej samej
wersji programu, scenariusza, kompilacji i środowiska.
