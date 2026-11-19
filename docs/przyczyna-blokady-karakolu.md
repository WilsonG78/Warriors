# Potwierdzona przyczyna zatrzymania karakolu

Dwa diagnostyczne przebiegi tego samego wejścia (ziarno 0): cycle-proof, 50 s, oraz cycle-block-proof, 35 s. Dodano wyłącznie zdarzenia diagnostyczne cycle_stage, cycle_x, cycle_y, cycle_speed i cycle_blocked; nie zmieniono rozstrzygania ruchu ani taktyki. CTest 2/2 przechodzi.

## Bezpośredni dowód

W 30 s 28 z 32 żołnierzy nominalnego pierwszego szeregu pozostaje w cycleStage=1 (boczne zejście), czterech osiągnęło stage=3. rotation jednostek nigdy nie wzrasta ponad 0. W 35-sekundowym przebiegu padły 32 strzały rajtarów.

W move() dopisano cycle_blocked dokładnie w gałęzi odrzucającej odcinek ruchu z powodu segmentDistance < suma promieni. Zarejestrowano 137 takich odrzuceń dla 28 jeźdźców; próbkowanie co 2 s, nie wszystkie odrzucenia. 134 odrzucenia dotyczą ciał tej samej jednostki; trzy dotyczą innej jednostki. Wszystkie zarejestrowane blokady wystąpiły w fazie 1.

Przykład: jeździec 322 w 30 s stoi, najbliższy sojusznik 337 jest w odległości 1,200615 m przy sumie promieni 1,2 m. Log z move() bezpośrednio potwierdza blokowanie manewrów przez sojuszników, zamiast wnioskować jedynie z tej odległości.

## Mechanizm

1. Po strzale cały przedni szereg dostaje jednocześnie boczny cel.
2. Ruch Mounted odbywa się w kierunku orientacji, a skręt ma limit; nie ma bocznych alternatyw omijania. Jeźdźcy nie potrafią wykonać poleconego skrętu i przejechać przez sąsiedni szereg/kolumnę. Kolizje prawidłowo odrzucają ruch.
3. states() zwiększa rotation tylko wtedy, gdy KAŻDY aktywny nieuciekający jeździec starego frontu ma cycleStage >= 2. Zablokowani pozostają w 1, więc następny szereg nie dostaje prawa ognia.
4. Dodatkowy błąd: jeździec, który dotrze z powrotem do kolumny, przechodzi z 3 do 0. Ponieważ rotation nadal wynosi 0, może zostać ponownie wysłany do 1 na podstawie cooldown, bez nowego strzału. Przykład ID 321: stage 2 w 24 s, 3 w 30 s, ponownie 1 w 32 s. Nie istnieje oddzielny stan „ukończyłem ten cykl i czekam”.

To złożenie niewykonalnego równoczesnego manewru z globalną barierą synchronizacji zatrzymuje rotację. Nie jest to brak amunicji ani nieskuteczność broni. Morale nie wyjaśnia startowego zatrzymania: przedni szereg pozostaje w rotacji 0 już po pierwszym ogniu, a odrzucenia ruchu są bezpośrednio zarejestrowane.

## Zakres koniecznej naprawy

Potrzebne jest sekwencyjne zwalnianie miejsca, wyjazd do przodu przed skrętem, kolejka dostępu do bocznego korytarza, trwały identyfikator ukończonego cyklu i dopuszczanie gotowych plików zamiast globalnego oczekiwania na cały szereg. Test akceptacyjny musi sprawdzać co najmniej trzy cykle i ponowny ogień tych samych jeźdźców, nie tylko pierwszy strzał.

Kod: src/simulation/simulation.cpp, decide()/move()/states(). Pełne surowe dane w outputs/kokenhausen/cycle-proof i cycle-block-proof. Diagnoza dotyczy zatrzymania karakolu; nie dowodzi, że to jedyna przyczyna rozbieżności całej bitwy z Petro.

## Naprawa kolejki kolumn

Usunięto globalną barierę i rotation. Każdy jeździec ma licznik rozpoczętych cykli; kolejność w kolumnie wynika z pierwotnego szeregu i tego licznika. Ogień zwiększa licznik i rozpoczyna wyjazd przed szyk. Następne fazy: skręt do własnego bocznego korytarza, przejazd na tył, powrót do kolumny. Cykl kończy jawne zdarzenie cycle_completed; cooldown sam nie rozpoczyna manewru. Kolumna zwalnia front po osiągnięciu korytarza, niezależnie od pozostałych kolumn.

Podczas manewru koń obraca się na postoju i przemieszcza z ograniczoną prędkością; ograniczenie prędkości nie dotyczy zwykłego podejścia. Korytarz biegnie w połowie odstępu kolumn, dlatego konny karakol wymaga spacing > 4*radius (walidowane). Oba eksperymentalne warianty mają spacing=3 m dla rajtarów, żeby zachować wspólną geometrię. To zmiana geometrii względem starych wyników: nie jest izolowanym porównaniem taktyki ze starą serią.

Test regresyjny obejmuje dwa szeregi w dwóch kolumnach: każdy z czterech agentów oddaje co najmniej trzy strzały i kończy co najmniej trzy pełne obiegi. CTest po końcowej zmianie przechodzi, git diff --check poprawny.

Końcowa próba Kokenhausen, seed=0, 813 agentów, 80 s: 130 strzałów rajtarów; zdarzenia {'cycle_depart': 130, 'cycle_turn_out': 42, 'cycle_front_cleared': 32}. Artefakty outputs/kokenhausen/file-queue-final-80. Zniknął stały limit 32 strzałów; nie jest to jeszcze weryfikacja całej bitwy ani pełnej skali.
