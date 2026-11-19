# Weryfikacja poprawek Kokenhausen

## Werdykt

Oczekiwane porównanie wyników z artykułem nadal nie zostało odtworzone. Dystansowa taktyka znacząco zwiększa ostrzał i straty RP, lecz w tej serii ani razu nie daje zwycięstwa Szwecji. Karakol nie realizuje powtarzalnego cyklu ognia.

## Metoda

Sześć kompletnych przebiegów po 240 s, 813 agentów, dt=0,1 s, wspólne ziarna 0–2. Stała binarka zachowana w outputs/kokenhausen/verification-fixed/warriors-used; SHA-256 w manifest.json. Każdy przebieg zachowuje scenario.json, summary.json i events.csv. Parametry wojsk i broni jednakowe; caracole/keepDistance określają wariant. Pominięte arc w karakolu przyjmuje tę samą domyślną wartość 2,1 rad co jawne arc wariantu dystansowego. Nie zmieniano kodu ani parametrów w trakcie serii.

| Wariant | Wygrane RP | Wygrane Szwecji | Nierozstrzygnięte | Śr. wyłączeni RP | Śr. wyłączeni Szwecji | Śr. strzały rajtarów |
|---|---:|---:|---:|---:|---:|---:|
| Karakol | 3 | 0 | 0 | 12.67 | 81.00 | 32.00 |
| Dystans | 1 | 0 | 2 | 109.33 | 155.33 | 4656.67 |

## Nieprawidłowości

W każdym przebiegu karakolu padły dokładnie 32 strzały, pierwszy w 22,6 s. To liczba odpowiadająca jednemu początkowemu szeregowi każdego ze skrzydeł (po 16 jeźdźców). Brak dalszych strzałów do 240 s dowodzi braku podtrzymania ostrzału; przyczyny utknięcia poszczególnych etapów wymagają telemetryki stanów rotacji. Hipoteza: jednoczesne boczne zejście zwartego szeregu blokuje się przez kolizje, a globalna bramka czeka na wszystkich. Nie należy nazywać obecnej rotacji ukończoną implementacją karakolu.

W wariancie dystansowym liczba strzałów wynosi 4476–4814, wyłączeni RP 94–120, wobec 12–13 przy karakolu. Efekt zmiany taktyki jest duży, lecz zwycięzcy nie odpowiadają eksperymentowi porównawczemu Petro. Dwa przebiegi są nierozstrzygnięte na limicie czasu; nie można uznać ich za porażki RP ani zwycięstwa Szwecji.

- kokenhausen_endurance-dt0.1-seed2: piechota szwedzka — aktywni 69, wyłączeni 21, uciekający 69.
- kokenhausen_endurance-dt0.1-seed1: piechota szwedzka — aktywni 70, wyłączeni 20, uciekający 70.
- kokenhausen_endurance_skirmish-dt0.1-seed2: piechota szwedzka — aktywni 33, wyłączeni 57, uciekający 15.
- kokenhausen_endurance-dt0.1-seed0: piechota szwedzka — aktywni 70, wyłączeni 20, uciekający 70.
- kokenhausen_endurance_skirmish-dt0.1-seed0: piechota szwedzka — aktywni 0, wyłączeni 90, uciekający 0.
- kokenhausen_endurance_skirmish-dt0.1-seed1: piechota szwedzka — aktywni 39, wyłączeni 51, uciekający 31.

## Ograniczenia i dalszy krok

To pilotaż trzech ziaren, nie dowód statystycznej stabilności. Brak pełnej skali 8126 agentów i porównania dt=0,05. Wyłączeni nie oznaczają historycznych poległych. Otwarty w IDE outputs/kokenhausen/demo/scenario.json to stare wejście: ta seria go nie zastępuje.

Najpierw należy rozwiązać przepustowość bocznego korytarza i usunąć blokowanie całej rotacji przez jednego jeźdźca, mierząc przejścia stanów i fizyczne pozycje. Następnie test co najmniej trzech kompletnych cykli ognia w małym oddziale. Dopiero po tym kolejna seria bitwy. Nie stroić obrażeń do zwycięzcy przy niedziałającej rotacji.

Analizator wyników: python3 analysis/verify_kokenhausen.py outputs/kokenhausen/verification-fixed. Szczegółowe metryki zapisuje verification.json.
