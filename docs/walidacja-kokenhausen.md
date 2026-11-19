# Walidacja Kokenhausen — audyt 19.11.2026

## Werdykt

Częściowa zgodność jakościowa; brak podstaw do uznania modelu za historycznie zwalidowany lub reprodukcję Petro. Audyt obejmuje kod, scenariusze i istniejące wyniki; nie wykonano nowej serii ani pełnego przebiegu 8126 agentów. Testy techniczne nie dowodzą zgodności historycznej.

## Źródła

- [Waniek, Petro (2014)](https://www.mimuw.edu.pl/~vua/files/waniek2014petro.pdf), sekcje II–V, tabele I–III. Odczyt indeksowanej treści; bezpośrednie pobranie zwracało HTTP 403. Układu ilustracji nie zweryfikowano wizualnie.
- [Waniek, AAMAS (2014)](https://www.ifaamas.org/Proceedings/aamas2014/aamas/p1407.pdf), sekcje 3–4.
- [Muzeum Wojska Polskiego](https://muzeumwp.pl/timeline/bitwa-pod-kokenhausen/), opis popularnonaukowy. Nie zastępuje niezależnej kwerendy źródłowej.

## Porównanie

| Kryterium | Punkt odniesienia | Stan Warriors / ocena |
|---|---|---|
| Skład | Petro IV-A: RP 2900 jazdy, 300 piechoty, 9 dział; Szwecja 4000, 900, 17 | Kategorie pełnego JSON zgodne; brak kanonierów. Pilotaż 813 agentów zmienia geometrię kontaktu. |
| Taktyka | Petro III-C: karakol, salwy, ponawiane szarże, kopie | Brak tych mechanik; bonus szarży i indywidualny ostrzał to uproszczenia. |
| Artyleria | Petro IV-B: obsługa, rozrzut i obszar rażenia | Powolny strzelec w pojedynczy cel. |
| Straty | Petro tabela II: średnia 10 prób; zabici RP 94, Szwecja 2552 | Demo: wyłączeni 12/89; inna skala i definicja, porównanie liczb niedopuszczalne. |
| Finał | Petro IV-C: zniszczenie osamotnionej piechoty szwedzkiej | W demo 82/90 piechurów aktywnych, wszyscy uciekają; 8 wyłączonych. Rozbieżność. |
| Kontrfaktyczny | Petro V: zmiana taktyki daje zwycięstwo Szwecji | Udokumentowane 20 prób Warriors: wyłącznie zwycięstwa RP. Zmieniono tylko keepDistance; eksperyment nie jest równoważny. |

Petro jest modelem porównawczym, nie obserwacją historyczną. Jego zgodność z historią to twierdzenie autora wymagające oceny źródeł.

MWP opisuje odparcie szwedzkiego ataku i kontratak husarii oraz istotne wsparcie artylerii na drugim skrzydle. Podaje 17 dział RP i około 20 szwedzkich, inaczej niż wybrany zestaw Petro. Rozbieżności należy zachować jako osobne warianty źródłowe. Nasz scenariusz uruchamia oba szwedzkie skrzydła jednocześnie; nie dokumentuje odrębnych faz tego opisu. Działo RP w demo jest wyłączone, a jego załamanie zapisano w 0,1 s: rola artylerii wymaga osobnego pomiaru, nie można przypisywać jej historycznego znaczenia na podstawie zwycięzcy.

## Dowody lokalne i ograniczenia

- `outputs/kokenhausen/demo/summary.json`: limit czasu 240 s, zwycięzca 0; szwedzka piechota jednostka 7: 82 aktywnych, 82 uciekających, 8 wyłączonych.
- `scenarios/kokenhausen*.json`, `tools/kokenhausen.py`: robocze pozycje, podział jazdy i czasy rozkazów; cała jazda RP ma profil husarii.
- `src/agents/profile.h`, `src/simulation/simulation.cpp`: brak punktów zdrowia; trafienie wyłącza, indywidualne morale, cofanie strzelca sterowane keepDistance.
- Wyniki serii przytoczono z `docs/kokenhausen.md`; nie przeliczano serii w tym audycie. Nie potwierdzono zgodności bieżących źródeł z binarką tworzącą stare artefakty.
- Nie oceniono zgodności przestrzennej z ilustracjami artykułu. Lewa/prawa strona wymaga uzgodnienia perspektywy; nazwy jednostek same tego nie dowodzą.

## Plan dojścia do walidacji

1. Dodać karakol, salwy, zdrowie i uzbrojenie husarii oraz cykl szarża–zbiórka–szarża; artylerię z obsługą i obszarem rażenia.
2. Kalibrować na niezależnych małych starciach, zamrozić parametry przed oceną całej bitwy. Nie dobierać ich wyłącznie do zwycięstwa RP.
3. Rejestrować fazy: kontakt skrzydeł, interwencja odwodu, załamanie jazdy, los piechoty oraz udział artylerii w wyłączeniach. Sprawdzić kolejność zamiast arbitralnych historycznych sekund.
4. Wykonać pełną skalę, powtarzane ziarna, dwa kroki czasu i analizę wrażliwości. Nie mnożyć strat pilotażu przez dziesięć.
5. Osobno ocenić scenariusz historyczny i eksperyment zmiany taktyki; brak odwrócenia wyniku jest wynikiem diagnostycznym, nie obaleniem hipotezy historycznej.

## Eksperyment z wytrzymałością

Dodano opcjonalne endurance, damage, rotację szeregów caracole oraz blastRadius/scatter. Domyślne wartości utrzymują stare scenariusze. Eksperymentalne scenariusze są osobnymi plikami `kokenhausen_endurance*.json`. Rotacja jest prototypem czasowym, nie pełną taktyką Petro; brak obsługi dział i cyklu ponawianych szarż.

Pierwsza para przebiegów (ziarno 42, 240 s, przed włączeniem obrażeń obszarowych):

| Wariant | Wyłączeni RP | Wyłączeni Szwecji | Uciekający Szwecji | Zwycięzca |
|---|---:|---:|---:|---|
| Rotacja szeregów | 6 | 71 | 389 | RP |
| Utrzymywanie dystansu | 22 | 95 | 345 | RP |

Wyniki zapisano w `outputs/kokenhausen/endurance-v1` i `endurance-skirmish-v1`; ich scenario.json przechowuje dokładne wejścia. Bieżące eksperymentalne JSON dodają już obszar rażenia, więc nie są wejściem tych dwóch przebiegów. Wariant dystansowy zwiększył straty RP, lecz nie odwrócił wyniku. Cel odtworzenia porównania Petro pozostaje nieosiągnięty. Nie należy przedstawiać tej zmiany jako zakończonej kalibracji.
