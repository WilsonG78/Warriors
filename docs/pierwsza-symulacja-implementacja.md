# Pierwsza symulacja — implementacja i weryfikacja

6 listopada 2026

## Stan implementacji

Powstał uruchamialny demonstrator C++20/EnTT na podstawie `pierwsza-symulacja-model.md`. Rozbudowano istniejące fabryki żołnierza i dowódcy oraz zachowano fazy pętli silnika. Początkowe funkcje obserwacji, rozkazów, walki i stanu były puste; wcześniejszy ruch nadpisywał pozycję zamiast dodawać przemieszczenie. Nowy silnik realizuje ruch przez zamiary i rozstrzyganie kolizji.

Działają scenariusze JSON, dwa poziomy agentów, lokalne obserwacje, opóźnione i warunkowe rozkazy, szyki, rów z przejściem, walka wręcz, wyłączenia, zmęczenie, morale, odwrót i ucieczka. Wyniki zawierają kopię scenariusza, bilans agentów, zdarzenia, metryki i trajektorie. Odtwarzacz HTML jest generowany przez `analysis/replay.py`.

## Sprawdzenia mechanik

18 testów integracyjnych uruchamia rzeczywistą binarkę. Obejmują powtarzalność, bilans, marsz i limit prędkości, rów/przejście i zatory 200 ludzi, dostarczanie rozkazów, lokalny warunek obserwacji, blokowanie ataków przez własny szereg, zasięg, łuk i obrót, jednoczesne wyłączenia, odwrót, ucieczkę i powrót z paniki. Osobno sprawdzane są jednorazowy szok po stracie, wpływ faktycznej orientacji na zagrożenie z flanki, porównanie marszu i czasu oczekiwania między atakami dla dwóch kroków oraz 100 symetrycznych pojedynków.

Silnik dodatkowo po każdym kroku sprawdza pozycje, przeszkody, nakładanie aktywnych agentów i zakresy morale/zmęczenia. Wszystkie 600 przebiegów pilotażowych zakończyły się bez naruszenia tych niezmienników.

## Pilotaż: trzy warianty, dwa kroki, po 100 ziaren

Ziarna 0–99 są wspólne dla wariantów. Każdy wariant ma 2 × 100 żołnierzy i limit 120 s. Kompilacja Release, GCC 14.2.0, C++20. Surowe wyniki: `outputs/first-model/pilot/results.csv`, agregaty: `aggregate.json`. `manifest.json` przechowuje SHA-256 użytej binarki, a `warriors-used` jej kopię, umożliwiając odtworzenie dokładnie tej serii. Szczegółowe zdarzenia morale i trajektorie były w pilotażu wyłączone, ale bilanse i podstawowe zdarzenia są zapisane.

„Wyłączeni” obejmują zabitych i rannych niezdolnych do dalszej walki; poniższe wartości nie są liczbą zabitych. Przedziały dotyczą częstości zwycięstwa strony 0 wśród wszystkich 100 prób, wraz z brakiem rozstrzygnięcia; użyto metody Wilsona, 95%.

| Wariant | dt [s] | Średnia wyłączonych | Mediana | Min–max | Wygrane 0 / 1 | Bez rozstrzygnięcia | 95% CI wygranej strony 0 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| open | 0.1 | 14.57 | 15 | 11–18 | 55 / 44 | 1 | 45.2–64.4% |
| open | 0.05 | 14.33 | 14 | 10–24 | 47 / 52 | 1 | 37.5–56.7% |
| trench | 0.1 | 13.26 | 13 | 9–17 | 36 / 37 | 27 | 27.3–45.8% |
| trench | 0.05 | 13.45 | 13 | 10–19 | 35 / 36 | 29 | 26.4–44.7% |
| flank | 0.1 | 16.26 | 16 | 9–30 | 36 / 58 | 6 | 27.3–45.8% |
| flank | 0.05 | 15.96 | 15 | 8–31 | 19 / 68 | 13 | 12.5–27.8% |

### Interpretacja

W otwartym terenie nie wystąpiła stała przewaga jednej strony: wygrane wyniosły 55/44 i 47/52. Rów zwiększył udział braku rozstrzygnięcia do 27–29%. Średnie liczby wyłączonych przy obu krokach są zbliżone we wszystkich trzech wariantach. Nie jest to formalny dowód równoważności dyskretyzacji.

**Wariant boczny pozostaje wrażliwy na krok czasu:** wygrane strony 0 spadły z 36 do 19, a liczba przypadków bez rozstrzygnięcia wzrosła z 6 do 13. Ten wynik nie spełnia podstaw do uznania całego modelu za niezależny od kroku czasu. Należy osobno zbadać ruch i rozstrzyganie kolizji przy kontakcie bocznym, ograniczenie obrotu oraz integrację morale. W tej implementacji nie ustalono jeszcze przyczyny tej różnicy. Nie dostrajano parametrów osobno dla wariantów w celu uzyskania oczekiwanego zwycięzcy.

Pojedynczy przebieg z ziarnem 42 może dać innego zwycięzcę niż sugeruje częstość w serii. Geometria podejścia od boku nie gwarantuje zwycięstwa atakującego; nie ma dodatkowego mnożnika trafień za samą nazwę scenariusza.

## Uruchomienie i odtwarzanie

```bash
uv run --locked python tools/dev.py test --config Release
uv run --locked python tools/dev.py run --config Release --scenario scenarios/open.json --output outputs/demo
uv run python analysis/replay.py outputs/demo
```

Otwórz `outputs/demo/replay.html` w swojej przeglądarce. Gotowe przykładowe odtwarzania zapisano też w `outputs/first-model/open`, `trench` i `flank`. Skrypt HTML przeszedł sprawdzenie składni JavaScript. Podgląd wizualny w przeglądarce narzędziowej był niedostępny, ponieważ jej polityka blokuje adresy `file://`.

Nowa seria:

```bash
uv run python analysis/experiments.py --output outputs/new-pilot --runs 100 --jobs 4
```

Wznowienie pilotażu dokładnie z zachowanej binarki:

```bash
uv run python analysis/experiments.py --engine outputs/first-model/pilot/warriors-used --output outputs/first-model/pilot --runs 100 --jobs 4 --resume
```

## Granice demonstratora

Nie jest to historycznie zwalidowany model Dary. Nawigacja obsługuje jeden pionowy rów i lokalne omijanie, bez pełnego wyszukiwania tras. W tłoku powstają zatory, a szyk może się rozpraszać. Wyłączeni nie blokują ruchu ciałami. Punkty zbiórki są uproszczonymi wyjściami. Profil parametrów jest wspólny dla wszystkich żołnierzy. Obserwacja jest kołowa, dowodzenie uproszczone, a kawaleria i ostrzał nie są zaimplementowane. Zachowano FetchContent z pierwotnej implementacji; integracja Conana pozostaje do wykonania.

Gotowy jest demonstrator mechanik z testami, zapisem i narzędziami eksperymentalnymi. Pozostają kalibracja, wyjaśnienie wrażliwości wariantu bocznego na krok czasu oraz walidacja historyczna przed wyciąganiem wniosków o rzeczywistych bitwach.
