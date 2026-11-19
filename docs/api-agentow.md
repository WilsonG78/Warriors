# API agentów i profili

Scenariusz określa planszę oraz skład wojsk. Każdy oddział (`Unit`) jest agentem
poziomu 2, a jego żołnierze (`Soldier`) agentami poziomu 1. Nazwa profilu jest
identyfikatorem konfiguracji, nie instrukcją dla silnika: nazwanie go `cavalry`
nie dodaje automatycznie konia. Mechaniki wynikają z obecnych komponentów.

## Profile w scenariuszu JSON

Opcjonalny obiekt `profiles` definiuje profile, a `units[].profile` wybiera jeden
z nich. Przykład profilu konnego łucznika:

```json
"profiles": {
  "mounted_archer": {
    "attributes": {
      "radius": 0.6,
      "speed": 3.5,
      "turnRate": 1.0,
      "perception": 35
    },
    "melee": {"range": 1.6, "interval": 1.8, "hitProbability": 0.12},
    "ranged": {
      "minRange": 3,
      "range": 30,
      "preferredRange": 20,
      "interval": 3,
      "hitProbability": 0.15,
      "arc": 2.1,
      "ammunition": 12
    },
    "mounted": {
      "acceleration": 2,
      "chargeMinSpeed": 2.5,
      "chargeHitBonus": 0.2
    }
  }
}
```

Do odpowiedniego wpisu w `units` dodaj `"profile": "mounted_archer"`.
Każdy oddział w JSON ma jeden profil dla wszystkich swoich członków.
Pełny scenariusz z piechotą, łucznikami, kawalerią i konnymi łucznikami znajduje
się w `scenarios/combined_arms.json`.

Pominięte `attributes` dziedziczą wartości z dotychczasowego `profile` na
poziomie scenariusza, a przy jego braku z domyślnych wartości C++. Dotyczy to
ruchu, rozmiaru, obserwacji, morale i zmęczenia. Profile nazwane nie dziedziczą
po sobie. Zarezerwowany profil `default` zachowuje zachowanie dawnej piechoty;
jednostka bez pola `profile` otrzymuje właśnie ten profil.

| Zdolność | Pominięcie pola | `null` | Obiekt |
| --- | --- | --- | --- |
| `melee` | Domyślna broń wręcz z parametrów dawnego `profile` | Brak walki wręcz | Nadpisanie parametrów broni wręcz |
| `ranged` | Brak ostrzału | Brak ostrzału | Broń dystansowa i własny zapas amunicji |
| `mounted` | Ruch pieszy | Ruch pieszy | Przyspieszenie, ruch zgodny z orientacją i bonus szarży |

Wszystkie pola `attributes` odpowiadają polom `Profile` w `src/agents/profile.h`.
Stare pola `range`, `attackInterval`, `hitProbability`, `attackArc` służą do
utworzenia domyślnej broni wręcz; nowe konfiguracje powinny określać broń przez
`melee` i `ranged`. Oba rodzaje broni mają `range` [m], `interval` [s],
`hitProbability` [0–1] i `arc` [rad]. Prędkość jest w m/s, przyspieszenie
w m/s², a `turnRate` w rad/s.

Walidacja obejmuje m.in. skończone liczby, prawdopodobieństwa, amunicję jako
nieujemną liczbę całkowitą, zasięg nieprzekraczający percepcji i minimalny
odstęp szyku większy niż średnica agenta. Musi zachodzić
`speed * dt <= radius`; szybsza jazda może wymagać mniejszego `dt`.
Zasięg wręcz musi wynosić co najmniej `2 * radius`. Przy bardzo różnych
rozmiarach przeciwników należy ustawić zasięg pozwalający dosięgnąć celu.
Nieznany profil jednostki jest błędem. Identyfikatory profili nie mogą zawierać
przecinków, cudzysłowów ani znaków nowego wiersza ze względu na eksport CSV.

## Zachowanie w silniku

- Obserwacja, ruch, obrót, morale i zmęczenie korzystają z atrybutów danego agenta.
  Rozmiary obu uczestników są uwzględniane przy kolizjach.
- Jednostka prowadzi punkt formacji z prędkością wynikającą z wybranego profilu
  i okresowego meldunku. Kontakt jej członków zatrzymuje podejście na dystansie
  właściwym dla ich dostępnej broni; dowódca nie zna globalnych pozycji wrogów.
- Agent wybiera broń wręcz, gdy cel jest w jej zasięgu. W pozostałych przypadkach
  może strzelać w zakresie `minRange`–`range`, jeśli ma amunicję. Każda próba
  strzału zużywa jeden nabój/strzałę, niezależnie od trafienia. Broń wręcz
  i dystansowa mają osobne czasy oczekiwania.
- Przy `Engage` strzelec dąży do `preferredRange`, a poniżej 85% tego dystansu
  próbuje się oddalić, jeśli `ranged.keepDistance` ma wartość `true` (domyślnie).
  `keepDistance: false` wyłącza ten manewr, pozwalając modelować ogień z pozycji.
  Nie implementuje to karakolu. Przy bezpośrednim kontakcie może wybrać broń wręcz.
  `Hold` nie nakazuje takiego odwrotu. Bez amunicji agent korzysta z broni wręcz,
  jeśli ją posiada; nieuzbrojony nadal wykonuje rozkazy ruchu.
- Atak wymaga orientacji w łuku broni i wolnego odcinka do celu. Ściany, rowy
  i aktywne ciała obu stron blokują zarówno ostrzał, jak i walkę wręcz.
- Jazda rozpędza się najwyżej o `acceleration * dt` w kroku i porusza zgodnie
  z orientacją, bez bocznych kroków piechoty. Obrót jest ograniczony przez
  `turnRate`. Hamowanie jest natychmiastowe — pełna dynamika konia nie jest
  modelowana. Szarża dodaje `chargeHitBonus` do prawdopodobieństwa ataku wręcz,
  gdy rzeczywista prędkość osiągnie `chargeMinSpeed`, a ruch jest skierowany
  na cel (iloczyn skalarny znormalizowanych kierunków > 0,8).

Ostrzał to natychmiastowe rozstrzygnięcie próby trafienia z prawdopodobieństwem
pomniejszonym przez zmęczenie. Trafienie wyłącza agenta, zgodnie z dawną walką.
Nie ma jeszcze lotu pocisków, balistyki, zdrowia, pancerza, przyjaznego ognia,
strzelania ponad szeregami, obrażeń obszarowych ani osobnego stanu konia.
To rozszerzalne zdolności demonstratora, bez kalibracji historycznej.

## API C++

Nagłówki publiczne:

- `agents/profile.h`: `AgentProfile`, atrybuty i definicje zdolności,
  `validateAgentProfile(profile, dt)`.
- `agents/basic_agent.h`: `create_agent(registry, profile, dt)`.
- `command/basic_commander.h`: `create_unit(registry, unit, profile, dt)` oraz
  `assign(registry, soldier, unit)`.

Fabryki walidują profil. `create_unit` tworzy jednostkę i jej agentów,
rozmieszcza ich w szyku oraz ustawia obustronne relacje. Pozycje na planszy
i kolizje początkowe dodatkowo sprawdza `Simulation`. Wynikiem fabryk jest
`entt::entity`. Domyślny `dt` w fabrykach wynosi 0,1 s; dla innego kroku należy
go przekazać jawnie. Cel rozkazu i jego typ można ustawić w `Unit::order`.

```cpp
#include <agents/basic_agent.h>
#include <command/basic_commander.h>

entt::registry world;
AgentProfile archer;
archer.name = "archer";
archer.attributes.perception = 35;
archer.melee.reset();
archer.ranged = RangedWeapon{};

Unit unit;
unit.id = 7;
unit.side = 0;
unit.count = 20;
unit.columns = 5;
unit.spacing = 0.85;
unit.anchor = {20, 30};
unit.rally = {3, 30};
auto unitEntity = create_unit(world, unit, archer, 0.1);
const auto &members = world.get<Unit>(unitEntity).members;
auto ammunition = world.get<RangedState>(members.front()).ammunition;
```

Cel CMake `warriors_agents` udostępnia fabryki, komponenty, nagłówki i zależność
EnTT. Kod klienta może go dołączyć przez `target_link_libraries(... PRIVATE
warriors_agents)`. Biblioteka tworzy agentów; wykonywanie ich zachowania w świecie
realizują systemy `Simulation`. Stare `basic_agent`, `basic_commander` i fabryka
`create_unit` przyjmująca funkcje pozostają dostępne.

`AgentProfile` jest konfiguracją kopiowaną przy tworzeniu. Opcjonalne zdolności
stają się komponentami EnTT: `MeleeWeapon`, `RangedWeapon`, `Mounted`.
`RangedState` zawiera niezależną amunicję i czas oczekiwania każdego agenta,
a `Soldier` jego morale, zmęczenie, status i czas oczekiwania broni wręcz.
Nie należy zmieniać konfiguracji agenta podczas trwania symulacji — siatka
kolizji i parametry zbiorcze są przygotowywane na podstawie scenariusza.

Nowa mechanika wymaga komponentu oraz systemu korzystającego z niego. Nowy
rodzaj wojsk oparty na istniejących zdolnościach wymaga tylko nowego profilu.

## Wyniki i uruchomienie

`trajectory.csv` zawiera dodatkowo `profile`, `radius`, `ammunition` (-1 bez broni
dystansowej) i rzeczywistą `speed`. `summary.json` zapisuje profil jednostki.
W `events.csv` pojawiają się `ranged_attack` oraz `charge`; dawny `attack` oznacza
walkę wręcz. `first_contact` obejmuje pierwszą próbę ataku obu rodzajów.
Odtwarzacz używa rzeczywistego promienia i oznacza jazdę ciemnym obrysem.

```bash
uv run --locked python tools/dev.py test --config Release
uv run --locked python tools/dev.py run --config Release --scenario scenarios/combined_arms.json --output outputs/combined-arms
uv run python analysis/replay.py outputs/combined-arms
```

## Uzupełnienia mechanik

`attributes.endurance` i `melee.damage` / `ranged.damage` określają kumulowane obrażenia (domyślnie 1). `attributes.casualtyShockRadius` ogranicza jednorazowy szok po stracie do lokalnego otoczenia (domyślnie 3 m, niezależnie od perception). `ranged.blastRadius` i `scatter` określają promień obrażeń oraz promień losowania punktu trafienia; wartość 0 zachowuje atak w pojedynczy cel. Ostrzał obszarowy może razić sojuszników.

`ranged.caracole=true` włącza eksperymentalną rotację: zejście bokiem, przejazd za szyk, powrót do kolumny. Każda kolumna ma niezależną kolejkę. Jeździec wyjeżdża przed front, zwalnia miejsce po wejściu w boczny korytarz i wraca za własną kolumnę. Obraca konia na postoju przed pokonaniem odcinka manewru. Dla konnego karakolu spacing musi być większe niż cztery promienie ciała. Nie ma gwarancji ukończenia manewru w zatłoczonym korytarzu. Należy stosować `keepDistance=false`; wariant dystansowy używa `caracole=false, keepDistance=true`.

Konni strzelcy mają osobny kierunek celowania obracany z limitem turnRate; kierunek jazdy nadal wyznacza orientacja konia. Walka wybiera alternatywne widoczne cele z legalnym dystansem, łukiem i linią ataku.
