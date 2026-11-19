# Warriors — model pierwszej symulacji

Propozycja techniczna do wspólnej implementacji · 4 listopada 2026

## 1. Cel i decyzja architektoniczna

Budujemy agentowy symulator starć na mapie 2D. Pierwsza wersja ma sprawdzić, czy proste reguły zachowania pojedynczych żołnierzy, połączone z dowodzeniem oddziałami, pozwalają uzyskać utrzymanie szyku, walkę i jego załamanie.

**Wybór: dwa aktywne poziomy agentów — oddział i żołnierz — oraz C++20 i EnTT.** Własne implementujemy reguły modelu, ruch, percepcję, walkę i eksperymenty. EnTT odpowiada za infrastrukturę ECS; nie piszemy własnego ECS. Python służy do uruchamiania serii eksperymentów i analizy wyników.

Inspiracją organizacji jest **Petro** Marcina Wańka [1], które rozdziela agentów oddziałów i żołnierzy. Petro dotyczy wojskowości XVII wieku. Przenosimy ideę hierarchii, a parametry i mechanikę dla VI wieku opracowujemy osobno. Propozycje poniżej są naszym projektem, a nie wiernym odtworzeniem Petro.

Docelowym przypadkiem historycznym jest **Dara (530)**, opisana przez Prokopiusza [2]. Pierwszy demonstrator jest uproszczonym eksperymentem inspirowanym tą bitwą, nie rekonstrukcją całego starcia.

## 2. Zakres pierwszej wersji

Pierwszy działający scenariusz zawiera dwa oddziały piechoty po 100 żołnierzy, płaską mapę, przeszkodę w postaci rowu z przejściem oraz walkę wręcz. Liczebność jest wyborem technicznym, nie historycznym oszacowaniem. Scenariusz musi pozwalać zmieniać liczebność i ustawienie bez przebudowy programu.

Uruchamiamy trzy warianty: starcie frontalne na otwartym terenie, starcie z rowem oraz starcie z początkowym ustawieniem umożliwiającym atak z boku. Nie nazywamy samego skośnego ustawienia atakiem z flanki: zagrożenie oceniamy względem rzeczywistego kierunku i lokalnego kontaktu oddziałów.

Pierwsza wersja obejmuje:

- ruch, orientację, zajmowanie miejsca i utrzymywanie formacji;
- ograniczoną percepcję i rozkazy oddziału;
- ataki w zasięgu broni, wyłączenie z walki i straty;
- zmęczenie, morale, odwrót i ucieczkę;
- parametryczny scenariusz, jawne ziarno losowe i zapis przebiegu;
- automatyczne sprawdzanie podstawowych własności modelu.

Poza pierwszą wersją pozostają kawaleria, łucznicy, pełna mapa Dary, autonomiczny wódz, pogoda i szczegółowa biomechanika broni. **Kawaleria i ostrzał będą potrzebne przed próbą historycznej walidacji pełnej Dary.** Sukces demonstratora piechoty nie dowodzi poprawności modelu tej bitwy.

## 3. Agenci i dowodzenie

### Żołnierz

Jeden agent reprezentuje jednego człowieka. Ma własną pozycję, orientację, stan i decyzję. Nie wymaga osobnego wątku ani obiektu z rozbudowaną hierarchią dziedziczenia.

| Dane | Znaczenie |
| --- | --- |
| Identyfikator i przynależność | Stabilny identyfikator, strona, oddział |
| Pozycja, prędkość, orientacja | Metry, m/s, radiany |
| Rozmiar | Promień zajmowanego miejsca w metrach |
| Stan | Zdolny do walki, wyłączony z walki, opuszczający pole |
| Zachowanie | Utrzymywanie szyku, marsz, walka, odwrót, ucieczka |
| Broń | Zasięg, czas między próbami ataku, parametry skuteczności |
| Morale i zmęczenie | Umowne wartości z przedziału 0–1 |
| Percepcja | Zasięg obserwacji, widoczni sąsiedzi i zagrożenia |
| Formacja i rozkaz | Miejsce w szyku i ostatni dostarczony rozkaz |

Żołnierz reaguje na lokalne zagrożenie i realizuje rozkaz w granicach swoich możliwości. Nie otrzymuje globalnej listy wrogów ani dokładnego morale przeciwnika. Pierwsza wersja może używać percepcji kołowej; jest to jawne uproszczenie, które później można zastąpić polem widzenia i przesłanianiem.

### Oddział

Agent oddziału przechowuje cel taktyczny, docelowy szyk, kierunek frontu, punkt zbiórki i stan dowodzenia. Jego podsumowanie jest wyliczane z żołnierzy: liczba zdolnych do walki, rozproszenie, udział uciekających i położenie. Nie ma osobnego zdrowia dublującego straty ludzi.

Na początku dostępne rozkazy to: `Hold`, `MoveTo`, `Engage` i `Withdraw`. Rozkaz zawiera wystawcę, odbiorcę, cel, czas wydania oraz czas dostarczenia. Opóźnienie jest parametrem eksperymentalnym, a nie ustaloną historycznie prędkością komunikacji. Dowódca korzysta z lokalnych obserwacji i opóźnionych podsumowań; analityka może znać stan całego świata, ale nie udostępnia go agentom.

Dowództwo armii jest na tym etapie planem zapisanym w scenariuszu. Warunki mogą wydać rozkaz po zauważeniu zdarzenia, ale nie mogą wymuszać śmierci przeciwników, ucieczki ani historycznego zwycięzcy.

## 4. Przestrzeń, ruch i formacja

Świat jest ciągły w 2D, a siatka przestrzenna służy tylko do szybkiego wyszukiwania sąsiadów. Unikamy porównywania każdej pary żołnierzy w każdym kroku.

Formacja składa się z miejsc względem punktu odniesienia oddziału i kierunku frontu. Żołnierz dąży do swojego miejsca, uwzględniając przeszkody, najbliższych ludzi i przeciwników. Szybkość i tempo skrętu są ograniczone. Punkt odniesienia również porusza się z ograniczoną prędkością; zmiana rozkazu nie teleportuje szyku. Miejsca po stratach pozostają puste w pierwszej wersji — automatyczne przeformowanie dodajemy później.

Kolizje obowiązują zarówno sojuszników, jak i przeciwników. System musi zapobiegać trwałemu nakładaniu agentów, przechodzeniu przez zwarte szeregi i przekraczaniu przeszkody między kolejnymi krokami. Nie modelujemy jeszcze fizycznego przepychania masą ciała.

Rów jest obszarem nieprzekraczalnym poza zdefiniowanym przejściem. To uproszczenie demonstratora; jego dokładny kształt, głębokość i możliwość przekraczania w modelu Dary wymagają osobnego uzasadnienia. Przejście powinno generować kolejkę i ograniczać przepustowość przez geometrię, bez dodatkowego arbitralnego mnożnika strat.

## 5. Walka, zmęczenie i morale

### Walka wręcz

Próbę ataku można wykonać tylko przeciw aktywnemu celowi w zasięgu, w dopuszczalnym kierunku i bez przeszkody między walczącymi. Obowiązuje czas między próbami. Ataki nie mogą dosięgać przez własne szeregi bez jawnej reguły dotyczącej broni.

Na początek używamy losowej próby wyłączenia celu z walki, zależnej od parametrów uzbrojenia, zmęczenia i sytuacji kontaktu. Stan „wyłączony” łączy zabitych i rannych niezdolnych do dalszej walki. Wyników nie raportujemy jako liczby zabitych.

Jeśli prawdopodobieństwo dotyczy pojedynczej próby, losowanie następuje tylko po zakończeniu czasu oczekiwania. Jeżeli użyjemy intensywności zdarzeń na sekundę, przeliczamy ją jako `p = 1 - exp(-lambda * dt)`. Zapobiega to zwiększaniu skuteczności przez samo zmniejszenie kroku czasu. Wartości skuteczności są parametrami modelu do analizy wrażliwości, nie faktami historycznymi.

### Zmęczenie

Ruch i walka zwiększają zmęczenie, odpoczynek je zmniejsza. Zmęczenie ogranicza szybkość oraz skuteczność walki. Tempo zmian ma jednostkę 1/s i jest ograniczone tak, by stan pozostał w przedziale 0–1.

### Morale

Morale reaguje na lokalne straty, bliskość wsparcia, zagrożenie z boku lub tyłu, zmęczenie i widok uciekających sąsiadów. Każdy składnik ma jawny współczynnik i zapis diagnostyczny. Unikamy wielokrotnego naliczania tej samej straty jako nowego zdarzenia w każdym kroku.

Poniżej progu paniki żołnierz ucieka w kierunku własnego punktu zbiórki, z zachowaniem kolizji. Powrót do działania wymaga wyższego progu morale i minimalnego czasu bez bezpośredniego zagrożenia. Ta histereza zapobiega przełączaniu zachowania co krok. Uporządkowany odwrót na rozkaz pozostaje osobnym stanem od ucieczki.

Oskrzydlenie powinno przede wszystkim zmieniać dostępne kierunki obrony, kontakt i morale. Ewentualny dodatkowy bonus skuteczności musi być osobno uzasadniony, aby nie liczyć tego samego efektu dwukrotnie.

## 6. Czas i wykonanie w EnTT

Początkowa propozycja to stały krok **0,1 s**, podlegający sprawdzeniu z krokiem 0,05 s. Wszystkie szybkości zmian odnosimy do czasu symulowanego. Pierwsza implementacja jest jednowątkowa.

Kolejność faz:

1. Utworzenie obserwacji ze stanu na początku kroku.
2. Dostarczenie rozkazów, których termin upłynął.
3. Decyzje oddziałów i przygotowanie nowych rozkazów do przyszłego dostarczenia.
4. Decyzje żołnierzy i zapis zamiarów ruchu oraz ataku.
5. Rozstrzygnięcie ruchu i kolizji.
6. Ponowne sprawdzenie zasięgu ataków; zebranie ich wyników przed nałożeniem strat.
7. Aktualizacja strat, zmęczenia, morale i stanów zachowania.
8. Aktualizacja podsumowań, metryk i warunków zakończenia.

Jednoczesne zebranie wyników ataków dopuszcza wzajemne wyłączenie dwóch walczących w tym samym kroku. Nie dajemy przewagi stronie aktualizowanej jako pierwsza.

Przykładowe komponenty EnTT:

```cpp
// Żołnierz
Position, Velocity, Orientation, Body, SoldierState,
Weapon, Morale, Fatigue, UnitMembership, FormationSlot, Intent

// Oddział
Formation, TacticalOrder, CommandState, UnitSummary
```

EnTT przechowuje dane i udostępnia widoki encji [3]. Logika pozostaje w naszych systemach: percepcji, dowodzenia, ruchu, walki i morale. Wersję biblioteki przypinamy w zależnościach obsługiwanych przez Conan.

Powtarzalność wymaga ziarna losowego, stabilnych identyfikatorów i kolejności rozstrzygania konfliktów. Nie opieramy semantyki modelu na przypadkowej kolejności iteracji ECS. Początkowo gwarantujemy powtarzalność w tym samym środowisku i kompilacji; zgodność bitowa między platformami wymaga dodatkowej pracy.

## 7. Scenariusz i wyniki

Wejściowy JSON powinien zawierać:

- wersję formatu, nazwę scenariusza, ziarno, krok i limit czasu;
- mapę, granice, przeszkody i punkty wyjścia;
- oddziały, liczebności, położenie, orientację i geometrię szyku;
- profile żołnierzy, broni, ruchu, morale i zmęczenia;
- początkowe rozkazy oraz warunki wydawania kolejnych;
- częstotliwość zapisu wyników;
- dla każdego parametru: jednostkę, pochodzenie, zakres niepewności i uzasadnienie.

Pochodzenie parametru oznaczamy jako: **źródło historyczne**, **wniosek ze źródła**, **założenie modelowe** lub **parametr techniczny**. Dokładna wartość w JSON nie oznacza dokładnej wiedzy historycznej.

Wynik uruchomienia obejmuje kopię scenariusza, ziarno, wersję programu i parametry kompilacji oraz:

| Plik | Zawartość |
| --- | --- |
| `summary.json` | Czas, powód zakończenia i wynik z dopuszczeniem braku rozstrzygnięcia |
| `units.csv` | Liczebność aktywnych, wyłączonych i uciekających, morale, zmęczenie, położenie |
| `events.csv` | Rozkazy, ich dostarczenie, ataki, wyłączenia, przejścia w ucieczkę |
| `trajectory.csv` | Opcjonalne próbki położenia i stanu żołnierzy do odtwarzania |

Mierzymy również błąd utrzymania szyku, czas do kontaktu, przepływ przez przejście oraz czas do załamania oddziału. Warunek załamania definiujemy w scenariuszu jako operacyjną metrykę, a nie dodatkowy mechanizm wymuszający panikę. Limit czasu może zakończyć eksperyment bez zwycięzcy.

## 8. Weryfikacja i walidacja

**Weryfikacja** sprawdza, czy kod realizuje reguły. **Walidacja** sprawdza, czy reguły wystarczają do opisu badanego zjawiska. Pierwszy demonstrator służy głównie weryfikacji i ocenie zachowania mechanik.

Minimalne sprawdzenia:

| Eksperyment | Kryterium |
| --- | --- |
| Ponowne uruchomienie | Identyczne wejście i środowisko dają identyczny zapis zdarzeń |
| Marsz bez przeciwnika | Oddział dociera do celu bez teleportacji i trwałego nakładania ludzi |
| Rów i przejście | Brak przekroczeń poza przejściem; ruch respektuje zajęte miejsce |
| Atak poza zasięgiem | Brak skutecznych prób; wyłączeni nie wykonują nowych działań |
| Bilans agentów | Każdy żołnierz ma dokładnie jeden stan zdolności; liczebności się zgadzają |
| Symetryczne starcie | W serii ziaren brak systematycznej przewagi identyfikatora strony lub kierunku mapy |
| Zmiana kroku czasu | Porównanie 0,1 s i 0,05 s nie wskazuje dużej zależności wyniku od dyskretyzacji |
| Morale i flanka | Kontrolowane warianty pokazują wpływ mechaniki; brak efektu też jest wynikiem do analizy |

Na początek wykonujemy po 100 uruchomień wariantu, najlepiej z tą samą listą ziaren między wariantami. To plan pilotażowy, nie gwarancja wystarczającej próby. Raportujemy rozkłady wyników i przedziały niepewności, nie tylko średnią lub pojedynczą animację. Przed oceną ustalamy tolerancje liczbowe ruchu i kryteria istotnej zmiany metryk.

Parametry dostrajamy na prostych eksperymentach. Następnie je zamrażamy i oceniamy nowe konfiguracje. Nie dobieramy osobno parametrów każdego scenariusza tylko po to, by otrzymać oczekiwany wynik.

## 9. Przejście do Dary

Przed pełnym scenariuszem trzeba dodać kawalerię, ostrzał, ograniczenia widoczności oraz koordynację kilku oddziałów. Osobno opracowujemy mapę, skład wojsk i alternatywne zakresy liczebności.

Podstawowym świadectwem jest Prokopiusz, *Historia wojen*, I.13–14 [2]. Opis rowów, rozmieszczenia sił i działań jazdy daje podstawę do porównywania jakościowego. Dominacja jednej narracji ogranicza możliwość niezależnego potwierdzenia szczegółów. Brakujących wymiarów, czasów i współczynników morale nie przedstawiamy jako danych pochodzących z kroniki.

Pełny model porównujemy z kolejnością i przestrzennym charakterem opisanych zdarzeń, a nie wyłącznie zwycięstwem Rzymian. Rejestrujemy, które zgodności wynikają z początkowego planu, a które powstały z interakcji agentów. Kolejna niezależna bitwa będzie potrzebna do oceny możliwości uogólnienia modelu.

## 10. Kolejność implementacji i definicja gotowości

1. Pętla czasu, scenariusz, EnTT, identyfikatory, RNG i metadane uruchomienia.
2. Siatka sąsiedztwa, marsz, kolizje, szyk i przeszkoda z przejściem.
3. Agent oddziału, lokalna percepcja i dostarczanie rozkazów.
4. Walka wręcz, wyłączenia, zmęczenie, morale, odwrót i ucieczka.
5. Zapis wyników, proste odtwarzanie trajektorii i eksperymenty kontrolne.

Pierwsza wersja jest gotowa, gdy wszystkie trzy warianty można uruchomić z JSON, odtworzyć ich wynik z ziarna, obejrzeć trajektorie i przeanalizować serię eksperymentów. Raport musi wskazywać znane ograniczenia. Rozbudowany interfejs graficzny nie jest warunkiem ukończenia tego etapu.

## 11. Źródła

1. **M. Waniek (2014), „Petro: A Multi-agent Model of Historical Warfare”**, WI-IAT Workshops, s. 412–419. DOI: [10.1109/WI-IAT.2014.196](https://doi.org/10.1109/WI-IAT.2014.196). [PDF autora](https://www.mimuw.edu.pl/~vua/files/waniek2014petro.pdf). Uzasadnia inspirację dwupoziomową organizacją modelu. Nie stanowi źródła parametrów dla Dary. Link autora bywa niedostępny; identyfikację publikacji umożliwia DOI.
2. **Prokopiusz z Cezarei, „Historia wojen”, księga I, rozdziały 13–14**, przekład angielski H. B. Dewinga. [Pełny tekst ksiąg I–II](https://www.gutenberg.org/files/16764/16764-h/16764-h.htm). Główne źródło historyczne do bitwy pod Darą; należy odróżniać tekst autora od wstępu tłumacza.
3. **EnTT — oficjalne repozytorium i dokumentacja**. [Repozytorium](https://github.com/skypjack/entt), [dokumentacja](https://skypjack.github.io/entt/). Źródło dotyczące implementacji ECS; nie uzasadnia historycznej poprawności reguł.

**Decyzja do realizacji:** zaczynamy od małego, mierzalnego modelu oddział–żołnierz w EnTT. Najpierw sprawdzamy mechaniki na eksperymentach kontrolnych, później budujemy scenariusz Dary.
