# Kokenhausen / Koknese — pierwsza próba modelowania

Scenariusz dotyczy bitwy z 23 czerwca 1601 r. To uruchamialny eksperyment
inspirowany pracami Marcina Wańka, a nie reprodukcja jego programu Petro.

## Źródła i wybór danych

1. Marcin Waniek, **Petro: A Multi-agent Model of Historical Warfare** (2014),
   DOI [10.1109/WI-IAT.2014.196](https://doi.org/10.1109/WI-IAT.2014.196),
   [PDF autora](https://www.mimuw.edu.pl/~vua/files/waniek2014petro.pdf).
   Dla składu wojsk wykorzystano sekcję IV-A; sekcje III i V są odniesieniem
   do oceny brakujących mechanik i wariantu porównawczego.
2. Marcin Waniek, **An Agent-Based Simulation of the Battle of Kokenhausen**,
   AAMAS 2014, s. 1407–1408,
   [oficjalne materiały konferencji](https://www.ifaamas.org/Proceedings/aamas2014/aamas/p1407.pdf).
3. [Muzeum Wojska Polskiego — opis bitwy](https://muzeumwp.pl/timeline/bitwa-pod-kokenhausen/).
   Materiał porównawczy, nie źródło parametrów silnika.

Przyjęto przybliżony skład z Petro IV-A: 2900 jazdy, 300 piechoty i 9 dział
Rzeczypospolitej przeciw 4000 jazdy, 900 piechoty i 17 działom szwedzkim.
Układ modeluje kawalerię na skrzydłach, centrum piechoty z działami oraz odwód
Rzeczypospolitej. Podział jazdy Rzeczypospolitej na grupy 1000/1300/600 jest
roboczy, a nie przepisany z imiennego zestawienia chorągwi. Całą tę jazdę
uproszczono do jednego profilu husarskiego.

Nie mieszamy zestawień różnych autorów: przykładowo opis MWP podaje inną
liczbę dział Rzeczypospolitej. Wybrane liczby są założeniem konkretnego
wariantu, a nie rozstrzygnięciem rozbieżności historiograficznych.

## Scenariusze i skala

| Plik | Jazda RP | Piechota RP | Działa-proxy RP | Jazda szwedzka | Piechota szwedzka | Działa-proxy szwedzkie | Razem |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `scenarios/kokenhausen.json` | 290 | 30 | 1 | 400 | 90 | 2 | 813 |
| `scenarios/kokenhausen_full.json` | 2900 | 300 | 9 | 4000 | 900 | 17 | 8126 |
| `scenarios/kokenhausen_skirmish.json` | 290 | 30 | 1 | 400 | 90 | 2 | 813 |

Pilotaż zmniejsza liczebności do około 10%, zaokrąglając małe grupy. Agent
pozostaje pojedynczym agentem z własną kolizją, morale i bronią — nie staje
się dziesięcioosobowym oddziałem. **Nie wolno mnożyć strat pilotażu przez 10**.
Zmiana liczebności zmienia gęstość i dynamikę kontaktu; nie wykazano
niezmienniczości modelu względem skali. Pełna konfiguracja ma 8100 agentów
żołnierzy i 26 agentów zastępujących działa. Nie zawiera osobnych kanonierów,
więc nie odpowiada liczebności wszystkich agentów w tabelach wynikowych Petro.

Wersja pełna przeszła kontrolę początkowych pozycji, kolizji, hierarchii oraz
pierwszego kroku. Pełne przebiegi i wyniki poniżej dotyczą wyłącznie pilotażu.

Plansza 520 × 360 m jest schematem otwartego pola. Pozycje, szerokości szyków,
rozdzielenie grup i harmonogram rozkazów są założeniami autora. Nie są
odczytanymi współrzędnymi historycznej mapy. Nie modelujemy miasta, oblężenia,
rzeki, wysokości ani orientacji względem północy. Brak rowów i ścian jest
świadomy: nie dodajemy fortyfikacji do starcia polowego bez danych o ich układzie.

## Co rzeczywiście robi model

- Husarze: broń wręcz, większy promień, szybszy ruch z przyspieszeniem i bonus
  za atak podczas ruchu w stronę celu.
- Rajtarzy: jazda z bronią dystansową i bronią wręcz. W wariancie podstawowym
  `ranged.keepDistance=false`: strzelają z pozycji, nie uciekają taktycznie przed
  bliskim przeciwnikiem. **To nie jest implementacja karakolu**.
- Piechota obu stron: ten sam profil, broń dystansowa z czasem oczekiwania
  i zapasem amunicji, broń wręcz przy bezpośrednim kontakcie.
- Działo-proxy: powolny agent z dalekosiężnym atakiem w pojedynczy cel;
  początkowo utrzymuje pozycję. Nie jest baterią ani zespołem obsługi.
- Szwedzkie skrzydła rozpoczynają ruch w chwili 0, skrzydła RP w 5 s,
  piechota RP w 12 s, a odwód w 35 s. To z góry zadany plan, nie rekonstrukcja
  historycznych czasów i nie decyzja agenta naczelnego wodza.

Wariant `skirmish` zmienia wyłącznie `profiles.reiter.ranged.keepDistance`
na `true`. Wszystkie statystyki, pozycje i rozkazy pozostają jednakowe.
To kontrolowane porównanie jednego zachowania, nie odtworzenie całego wariantu
alternatywnego z Petro. Nie wymuszamy zwycięzcy, załamania ani historycznych strat.

Najważniejsze różnice względem Petro i historii:

- brak zdrowia/pancerza, łamania kopii, ponownych zorganizowanych szarż,
  obrotu całych formacji, salw i rotacji szeregów;
- działa nie mają obsługi, rozrzutu, lotu pocisku ani obrażeń obszarowych;
  trafienie wyłącza cel tak samo jak trafienie inną bronią;
- aktywne ciała blokują linię każdego ataku; model nie potrafi strzelać ponad
  szeregami, więc skuteczność artylerii jest szczególnie uproszczona;
- morale i utrata zdolności do walki po pojedynczym trafieniu to reguły naszego
  demonstratora; `disabled` nie rozróżnia rannych, zabitych i uszkodzonych dział;
- parametry są hipotezami w metrach i sekundach. Nie skopiowano wartości
  z tabeli Petro, wyrażonych w innych jednostkach i używanych z inną mechaniką.

## Uruchomienie i odtwarzanie

```bash
uv run --locked python tools/dev.py test --config Release
uv run --locked python tools/dev.py run --config Release --scenario scenarios/kokenhausen.json --output outputs/kokenhausen/new-demo
uv run python analysis/replay.py outputs/kokenhausen/new-demo
```

Otwórz wygenerowany `replay.html`. Niebieski oznacza Rzeczpospolitą, czerwony
Szwecję, pomarańczowy ucieczkę, a szary wyłączenie. Checkbox pozwala wyłączyć
nazwy oddziałów. Gotowe odtwarzanie pierwszej próby: `outputs/kokenhausen/demo/replay.html`.

Generator zapisuje do nowego pliku i chroni istniejące scenariusze:

```bash
python tools/kokenhausen.py --scale 0.1 --output scenarios/my-kokenhausen.json
python tools/kokenhausen.py --scale 1 --output scenarios/my-kokenhausen-full.json
python tools/kokenhausen.py --scale 0.1 --skirmish --output scenarios/my-skirmish.json
```

Mała seria porównawcza, te same ziarna dla wariantów i dwóch kroków czasu:

```bash
uv run python analysis/experiments.py --output outputs/kokenhausen/new-pilot --runs 5 --jobs 3 --scenarios scenarios/kokenhausen.json scenarios/kokenhausen_skirmish.json --dt 0.1 0.05
```

## Pierwszy przebieg, ziarno 42

Limit 240 s, krok 0,1 s. Wynik silnika: strona 0, Rzeczpospolita. Zakończenie
nastąpiło przez limit czasu, a nie usunięcie wszystkich agentów przeciwnika.
W chwili zakończenia wszyscy aktywni Szwedzi byli w stanie ucieczki; po stronie
RP pozostali agenci aktywni i nieuciekający, co spełnia kryterium zwycięzcy.

| Strona | Początkowo | Aktywni na końcu | W tym uciekający | Wyłączeni | Opuścili pole |
| --- | ---: | ---: | ---: | ---: | ---: |
| Rzeczpospolita | 321 | 308 | 0 | 12 | 1 |
| Szwecja | 492 | 162 | 162 | 89 | 241 |

Bilans obejmuje także działa-proxy. Pierwszy kontakt, 0,1 s, oznacza pierwszą
próbę strzału działa-proxy, a nie zderzenie kawalerii. Te liczby nie są
estymatą historycznej liczby poległych i nie stanowią kalibracji na historię.

## Weryfikacja techniczna

Release zbudowany przez CMake. CTest uruchomił test API C++ oraz 36 testów
integracyjnych Pythona — wszystkie przeszły. Nowe sprawdzenia obejmują
wyłączenie taktycznego cofania strzelca, bilans i geometrię obu skal Kokenhausen
oraz identyczność składów i statystyk wariantu porównawczego. Sprawdzono też
zgodność trzech plików JSON z generatorem i składnię JavaScript odtwarzacza.
Nie wykonano wizualnej kontroli odtwarzacza w przeglądarce.

Wyniki pilotażu są lokalnymi artefaktami w ignorowanym przez Git katalogu
`outputs/kokenhausen/`. Demo zawiera `manifest.json` z SHA-256 binarki, wejścia
oraz źródeł. Seria porównawcza zachowuje kopię binarki i jej SHA-256, wejścia,
surowe przebiegi, `results.csv` i `aggregate.json`. Dokument i scenariusze są
plikami projektu; wyników nie dodano do Git.

## Seria porównawcza: 20 przebiegów
Ziarna 0–4 są wspólne dla dwóch wariantów i kroków 0,1 oraz 0,05 s.
| Wariant | dt [s] | Próby | Wygrane RP / Szwecji | Bez rozstrzygnięcia | Średnia wyłączonych, obie strony |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ogień z pozycji | 0.1 | 5 | 5 / 0 | 0 | 106.2 |
| Ogień z pozycji | 0.05 | 5 | 5 / 0 | 0 | 100.0 |
| Utrzymywanie dystansu | 0.1 | 5 | 5 / 0 | 0 | 113.2 |
| Utrzymywanie dystansu | 0.05 | 5 | 5 / 0 | 0 | 104.8 |

Rzeczpospolita wygrała we wszystkich 20 przebiegach. Zmniejszenie kroku
zmieniało bilans wyłączeń, choć w tej małej próbie nie zmieniło zwycięzcy.
Pięć prób na warunek to pilotaż, nie dowód stabilności ani historycznej
poprawności. Dla 5 zwycięstw na 5 prób przedział Wilsona 95% wynosi około
56,6–100%; nie należy interpretować wyniku jako pewności zwycięstwa.

Wariant dystansowy nie odwrócił wyniku. Nie reprodukujemy więc wniosku
eksperymentu alternatywnego Petro; różnią się zarówno mechaniki bazowe,
jak i zakres samej zmiany taktyki. Wynik identyfikuje kierunek dalszych prac,
a nie obala hipotezy o historycznej taktyce rajtarów. Najpierw potrzebne są
karakol i spójne zachowanie formacji, zdrowie/pancerz oraz artyleria
z obsługą i rozrzutem, potem niezależna kalibracja na małych starciach.
