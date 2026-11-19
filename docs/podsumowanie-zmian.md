# Podsumowanie zmian przygotowanych do commita

## Zakres

Zmiany obejmują cały dotychczasowy niezacommitowany rozwój demonstratora Warriors: silnik, scenariusze, narzędzia eksperymentalne, testy oraz dokumentację. Nie jest to wyłącznie poprawka ostatniego błędu karakolu.

## Silnik i API

- Symulacja C++20/EnTT w ciągłej przestrzeni 2D, z osobnymi agentami żołnierza i oddziału oraz dwukierunkową przynależnością.
- Rozkazy Hold, MoveTo, Engage i Withdraw, opóźnienia dostarczenia, raporty i warunkowanie lokalnym kontaktem.
- Nazwane profile i niezależne zdolności walki wręcz, ostrzału i jazdy; walidacja parametrów i geometrii wejścia.
- Kolizje, siatka przestrzenna, przeszkody prostokątne i planowanie drogi, morale, zmęczenie, panika i wycofanie.
- Opcjonalna wytrzymałość i kumulowane obrażenia; amunicja, przeładowanie, bonus szarży, rozrzut i obszar rażenia dział.
- Alternatywne osiągalne cele ostrzału, domykanie martwej strefy broni oraz osobny ograniczony szybkością kierunek celowania konnego strzelca.
- Lokalny promień szoku po stracie casualtyShockRadius, domyślnie 3 m zamiast całego promienia obserwacji.

## Naprawa karakolu

Poprzedni prototyp zatrzymywał ostrzał po pierwszych 32 strzałach. Bezpośrednia diagnostyka potwierdziła blokowanie bocznego zejścia przez ciała sojuszników i globalne oczekiwanie na cały szereg.

Obecna wersja stosuje niezależną kolejkę każdej kolumny. Jeździec po strzale wyjeżdża przed front, skręca do własnego korytarza, przejeżdża za szyk i wraca do kolumny. Licznik cykli zmienia się wyłącznie po strzale, więc cooldown nie uruchamia ponownego zejścia. Konie nie przenikają przez siebie; przed manewrem obracają się na postoju. Limit prędkości manewru nie spowalnia zwykłego podejścia.

Dla konnego karakolu walidacja wymaga spacing > 4*radius. Oba eksperymentalne warianty Kokenhausen mają odstęp rajtarów 3 m. Zmiana geometrii oznacza, że dawnych wyników nie należy przedstawiać jako izolowanego porównania samej taktyki z obecną wersją.

## Scenariusze i narzędzia

- Przykłady: otwarte pole, rów, flanka, teren z przeszkodami i wojska mieszane.
- Kokenhausen: podstawowy pilotaż 813 agentów, konfiguracja pełna 8126 agentów, wariant dystansowy i osobne eksperymenty z wytrzymałością.
- Generator scenariuszy tools/kokenhausen.py chroni przed nadpisaniem istniejących plików.
- analysis/replay.py generuje odtwarzacz HTML z trajektorii.
- analysis/experiments.py prowadzi serie na wspólnych ziarnach, archiwizuje binarkę i zapisuje statystyki.
- analysis/verify_kokenhausen.py zestawia straty obu stron, zwycięzców i ostrzał rajtarów z zachowanych przebiegów.

## Weryfikacja

- Release został zbudowany przez CMake.
- CTest: test API C++ oraz 42 testy integracyjne Pythona.
- Regresje obejmują wytrzymałość, martwą strefę, lokalny szok morale oraz wielokrotny karakol: każdy z czterech agentów w dwóch kolumnach oddaje co najmniej trzy strzały i kończy co najmniej trzy pełne obiegi.
- Końcowa próba nowej kolejki: 813 agentów, seed 0, 80 s, 130 strzałów rajtarów. Potwierdza przekroczenie blokady pierwszych 32 strzałów, nie waliduje wyniku całej bitwy.
- Seria sześciu przebiegów po 240 s opisana w weryfikacja-poprawek-kokenhausen.md dotyczy wersji PRZED naprawą kolejki: karakol 3 zwycięstwa RP; dystans 1 zwycięstwo RP i 2 nierozstrzygnięcia. Nie są to wyniki końcowej wersji.

## Ograniczenia

Model nadal nie jest zwalidowaną rekonstrukcją historyczną ani reprodukcją Petro. Brak końcowej pełnej serii po naprawie kolejki, kontroli dt=0,05 i pełnoskalowej walidacji. Działa nie mają obsługi, brak pełnej mechaniki kopii i ponawianych szarż husarii. Wyłączenie nie rozróżnia rannych i zabitych, a strat pilotażu nie wolno mnożyć przez dziesięć. Przepustowość manewru pod presją przeciwnika wymaga dalszych pomiarów.

Dokumenty diagnoz i walidacji zachowują historię eksperymentów; ich wyniki należy czytać wraz z oznaczeniem wersji. outputs/kokenhausen/demo pozostaje starym lokalnym demo.

## Zawartość commita

Do repozytorium przeznaczone są źródła, testy, scenariusze, dokumentacja i skrypty. Wyniki outputs/, build/, środowisko .venv/, cache oraz lokalne katalogi konfiguracji są ignorowane i nie powinny wejść do commita. Wyniki pozostają lokalnymi artefaktami; dokumentacja wskazuje ich ścieżki.

Proponowany tytuł commita:

    feat: add agent battle simulation and Kokenhausen scenarios with caracole fixes
