# Główna diagnoza Kokenhausen

## Wniosek

Największym problemem jest niewydolna realizacja taktyki rajtarów: model nie wytwarza wiarygodnego ostrzału ani manewru, zanim rozstrzygnie starcie morale. Nie należy teraz kalibrować prawdopodobieństwa zwycięstwa przez zmianę statystyk. Dwa warianty nie są jeszcze kontrolowanym porównaniem historycznych taktyk.

## Twarde dane

Przeanalizowano events.csv i trajectory.csv istniejących przebiegów endurance-v1 i endurance-skirmish-v1 (813 agentów, seed 42, 240 s). ID 321–720 odpowiadają rajtarom, co potwierdza początkowa trajektoria.

| Miara rajtarów | Rotacja | Dystans |
|---|---:|---:|
| Liczba ludzi | 400 | 400 |
| Strzelcy, którzy oddali choć jeden strzał | 10 | 291 |
| Wszystkie strzały | 10 | 772 |
| Trafienia strzeleckie | 4 | 432 |
| Pierwszy strzał [s] | 100,7 | 22,3 |
| Pierwsza ucieczka [s] | 43,0 | 40,4 |
| Pozostała amunicja w 240 s | 7190/7200 | 6428/7200 |

To nie jest porównanie skutecznego karakolu ze skuteczną walką dystansową. W pierwszym wariancie ostrzał praktycznie nie istnieje. Zmiana daje 77 razy więcej strzałów, ale nadal zużywa tylko 10,7% początkowej amunicji. Brak odwrócenia wyniku nie jest obecnie dowodem przeciw skuteczności odmiennej taktyki.

## Łańcuch przyczyn w kodzie

1. **Rotacja nie jest sterowana wykonaniem manewru.** decide() wybiera szeregi na podstawie globalnego czasu modulo liczba szeregów. fight() dopuszcza do ostrzału nominalny szereg niezależnie od faktycznej pozycji i dotarcia do frontu. Zegar nie czeka na wykonanie przegrupowania ani gotowość broni. Komentarz o rotacji rozładowanych jeźdźców jest zbyt mocny: kod nie sprawdza ich rozładowania.
2. **Zwarte szeregi nie mają drogi rotacji.** Zmienia się jedynie współrzędna w głąb szyku, bez bocznego korytarza. Koń ma ruch do przodu, ograniczony obrót i brak bocznych alternatyw omijania. Zamiana przedniego i tylnego szeregu wymaga ominięcia pozostałych. Kolizje prawidłowo blokują przenikanie, ale taktyka nie wyznacza wykonalnej trasy.
3. **Ruch i celowanie używają tej samej orientacji.** Mounted podczas ruchu patrzy na kierunek marszu. Obrót do tyłu podczas manewru może wykluczać strzał w łuku broni. Wariant dystansowy ma dodatkowo łuk 2π, a rotacja domyślny 2,1 rad: poprzednie eksperymenty zmieniają więcej niż sam wybór taktyki. Liczb nie wolno przedstawiać jako izolowanego efektu keepDistance.
4. **Wybrany cel może być nieosiągalny, choć inne są osiągalne.** observe() wybiera najbliższego przeciwnika, bez uwzględnienia linii strzału. fight() odrzuca zablokowany atak bez wyszukania alternatywnego celu. attackClear() blokują wszystkie aktywne ciała. Szereg może bezczynnie celować w przeciwnika zasłoniętego przez kolegę.
5. **Martwa strefa broni.** Dla rajtara zasięg wręcz wynosi 1,5 m, minRange ostrzału 3 m. Między nimi decide() może zatrzymać żołnierza, korzystając z zasięgu broni dystansowej, podczas gdy fight() nie dopuszcza żadnego ataku. To rozbieżność między planowaniem a wykonaniem.

Punkty 1–5 wynikają bezpośrednio z kodu. Ich indywidualnych udziałów w utraconych strzałach nie zmierzono: potrzebne są liczniki powodów odrzucenia ataku. Nie przypisujemy całych 99,9% niewykorzystanego ognia jednemu warunkowi.

## Drugi mechanizm: nadmiernie rozległy szok morale

observe() zapisuje neighbors w całym promieniu perception. states() nakłada casualtyShock za każdą świeżą stratę z tej listy, bez ograniczenia do własnej jednostki lub bliskiego otoczenia. Dla rajtara promień wynosi 55 m. Jeden poległy sojusznik może więc jednocześnie obniżyć morale wielu odległych żołnierzy. Wsparcie jest liczone tylko w 3 m i ograniczone do czterech osób. To asymetria skali przestrzennej stresu i odbudowy.

Nowy eksperyment kontrolny: identyczne wejście z endurance-skirmish-v1, seed 42, skrócone do 80 s, diagnostyka włączona. Drugi wariant wyłącza WYŁĄCZNIE ciągłe flankStress, fatigueStress i fleeingStress. casualtyShock pozostaje. Bez zmiany parametrów wojsk i taktyki.

| Miara w 80 s | Bazowy | Bez trzech stresów |
|---|---:|---:|
| Uciekający rajtarzy | 43 | 4 |
| Wyłączeni rajtarzy | 38 | 42 |
| Strzały rajtarów | 562 | 678 |
| Wyłączona jazda RP | 12 | 16 |

Wyłączenie tych stresów ograniczyło ucieczkę o około 91% i zwiększyło ostrzał o około 21%. Jest to dowód wpływu morale w tym przebiegu, nie dowód uzyskania właściwego wyniku całej bitwy. Oba wyniki w 80 s są nierozstrzygnięte. Nie izolowano osobno flanki, zmęczenia i zarażania paniką.

Suma zapisanych zmian morale rajtarów w bazowym przebiegu diagnostycznym: straty −252,525; flanka −42,908; zmęczenie −44,895; ucieczka innych −24,654; odbudowa +123,122. Są to sumy wkładów PRZED ograniczeniem morale do [0,1], a nie bilans końcowego morale. Największym ujemnym składnikiem jest szok od strat. Nie wolno z tych sum wyliczać procentowej przyczynowości.

## Pozostałe ograniczenia kalibracji

- Przeniesiono wytrzymałość, obrażenia i celność z tabeli Petro, lecz nie spójną skalę czasu, zasięgów i całego algorytmu. To eksperyment hybrydowy, nie reprodukcja.
- Rajtar ma 18 strzałów po 10 obrażeń, husarz 200 wytrzymałości. Jeden rajtar nie zabije pełnozdrowego husarza nawet przy wszystkich trafieniach; potrzebna jest współpraca ogniowa. Sama ta nierówność nie dowodzi błędu, ale uwydatnia znaczenie wyboru celów i koncentracji ognia.
- 813 agentów ma inną gęstość i długość frontu niż pełna bitwa. Wyniki strat nie skalują się liniowo.
- Artyleria obszarowa nie była włączona w opisanych parach. Brakuje obsługi i zależności przeładowania od kanonierów.

## Kolejność napraw

1. Dodać telemetryczne powody braku strzału i stan manewru. Najpierw mały test rajtarów: rzeczywista rotacja, liczba strzelających, brak kolizji i sensowna szybkostrzelność.
2. Zastąpić zegar rotacji maszyną stanów: podejście, gotowość frontu, ogień, boczne zejście, przejazd na tył, przeładowanie. Rozdzielić kierunek ruchu konia i dozwolony kierunek strzelania.
3. Wspólny algorytm wykonalnego celu dla decide() i fight(); uwzględnić minRange i alternatywne cele.
4. Ograniczyć zasięg szoku strat oraz rozdzielić lokalne morale od paniki jednostki. Każdą zmianę porównać osobno; nie usuwać morale wyłącznie po to, by odwrócić wynik.
5. Dopiero po poprawnych mikrostarciach przeprowadzić serie pełnej bitwy i porównanie z Petro. Nie uznawać samego zgodnego zwycięzcy za sukces.

Artefakty nowego eksperymentu: outputs/kokenhausen/diagnostic-skirmish-80 oraz diagnostic-no-stress-80; każdy zawiera scenario.json, summary.json i events.csv. Analiza nie zmienia mechanik ani statystyk produkcyjnych scenariuszy.

## Wdrożone poprawki

Dodano lokalny casualtyShockRadius (domyślnie 3 m), alternatywne osiągalne cele, domykanie dystansu w martwej strefie, osobny ograniczony szybkością obrót celowania konnego strzelca i identyczny łuk broni w obu wariantach eksperymentalnych. Rotacja korzysta ze stanu jednostki oraz bocznego zejścia i przejazdu za szykiem; nie jest już zegarem modulo. Wciąż jest prototypem: zatłoczony korytarz może opóźniać manewr.

Release i CTest przechodzą. Nowe regresje: martwa strefa, odległa strata, nieprawidłowy promień szoku i możliwość wczesnego strzału przedniego szeregu karakolu. Nie jest to jeszcze test wielokrotnej kompletnej rotacji w dużym tłoku.

| Przebieg | Strzały rajtarów | Pierwszy strzał [s] | Uciekający rajtarzy na końcu |
|---|---:|---:|---:|
| fixed-caracole-80 | 2 | 32.0 | 3 |
| fixed-skirmish-80 | 790 | 22.3 | 10 |
| fixed-final-caracole-40 | 2 | 32.0 | 0 |
| fixed-final-skirmish-40 | 220 | 22.3 | 0 |

Przebiegi 80 s wykonano przed ograniczeniem szybkości osobnego celowania; przebiegi final-40 na końcowej wersji. Różny czas i nowa artyleria obszarowa uniemożliwiają traktowanie tych danych jako izolowanego pomiaru jednej poprawki względem starszej pary v1. To kontrola działania, nie końcowa walidacja historyczna. Wyniki nie potwierdzają jeszcze odwrócenia zwycięzcy ani zgodności strat z Petro.

Dalsza kontrola wykryła nadpisywanie trasy karakolu przez ogólne podejście do przeciwnika. Po usunięciu konfliktu końcowa wersja oddała 32 strzały rajtarów w 40 s (`fixed-route-caracole-40`), wobec 2 przed tą korektą. Końcowy wariant dystansowy oddał 220 strzałów w 40 s. Nadal wymagana jest ocena pełnych cykli rotacji w tłoku i całej bitwy. CTest po ostatniej zmianie: 2/2 zestawy poprawne; git diff --check bez błędów.
