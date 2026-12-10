# rgb_state_machine — specyfikacja dla agenta implementującego

**Status:** ustalenia projektowe do implementacji QMK Community Module. Nie jest to opis istniejącej implementacji ani
zatwierdzona sygnatura publicznego API.

## 1. Cel i kontekst

Jest pusty (zawiera `README.md` - ten plik) QMK Community Module `rgb_state_machine` do funkcyjnej sygnalizacji za
pomocą RGB LED-ów
klawiatury. Moduł ma umożliwiać wielu niezależnym klientom sterowanie grupami klawiszy, w tym animowanie ich kolorów w
czasie, jako nakładka na naturalny efekt QMK RGB Matrix.

Projekt jest koncepcyjnie spokrewniony z `led_state_machine`, ale nie jest jego rozszerzeniem ani jego zależnością.
Wspólna jest idea tokenów reprezentujących niezależne wskazania. Różnice: kolor, grupy LED-ów, dynamiczne rozwiązywanie
keycodes, relacja many-to-many oraz transparentność zamiast binarnego sterowania GPIO.

Repozytoria odniesienia:

- https://github.com/jb-qmk/rgb_state_machine - tu ma się znaleźć kod `rgb_state_machine`
- https://github.com/jb-qmk — organizacja, docelowy właściciel modułu.
- https://github.com/jb-qmk/qmk — External Userspace i External Overlay, branch `main`, środowisko integracyjne.
- https://github.com/jb-qmk/led_state_machine — wzorzec token-based API i niezależnych wskazań.
- https://github.com/qmk/qmk_firmware — aktualny upstream, jedyne źródło prawdy dla API QMK.

Czysty upstream QMK jest tu (filesystem) `../qmk_firmware` . Nie modyfikować `qmk_firmware`; własny kod pozostaje w
niezależnym module oraz w userspace. Moduł nie zna konkretnej klawiatury, keymapy użytkownika ani innych Community
Modules.

## Słownik: wszędzie gdzie jest mowa o LEDach - jest mowa o klawiszach podświetlonych przez "RGB Matrix"

## 2. Ustalenia obowiązujące

## Sandbox:

Założenia:

- layout klawiatury jest statyczny. Nie ma VIA, nie ma "Dynamic Layers",
- można część obliczeń wykonać wcześnie, żeby ich nie powtarzać po każdej zmianie stanu
- czyli można zmapować keycode+layers dość wcześnie

### use case 1

W kodzie `users/jbanaszczyk/jbanaszczyk.c` jest fragment kodu `rgb_matrix_indicators_user`.

- Ten kod trzeba zastąpić przez `rgb_state_machine`
- Gdzieś w jakimś `init` trzeba wygenerować token dla "chat_mode_notification"
- Trzeba przypisać token do keycode `KC_ENTER`. Chyba może być w czasie inicjalizacji, albo oddzielne wywołanie API
- Ten token jest używany do wskazania stanu "chat mode"
- Może być więcej klawiszy zmapowanych do `KC_ENTER`
- Ten konkretny token / klawisz ma świecić gdy: `chat_mode_is_active` dla klawiszy `KC_ENTER` w aktualnej warstwie
  `get_active_layer()`.
- Jeśli nie ma żadnego klawisza zmapowanego do `KC_ENTER` w aktualnej warstwie `get_active_layer()`, to token nie ma
  świecić (nie świeci == transparentny, będzie później)
- Oczywiście integracja `chat_mode_is_active` będzie w userspace (albo w module `chat_mode`), oczywiście nie w module
  `rgb_state_machine`.

### use case 2

Tego kodu jeszcze nie ma, się napisze.

W layer `LAYER_RALT` są klawisze odpowiedzialne za mysz: `MS_BTN2`, `MS_BTN3`, `RA_DRAG_ENT` i inne. Chodzi o to, żeby
RGB je podświetlało, jeśli jest aktywna `LAYER_RALT`

- Gdzieś w jakimś `init` trzeba wygenerować token dla "mouse_notification"
- Trzeba przypisać token do keycodes `MS_BTN2`, `MS_BTN3`, `RA_DRAG_ENT`, ..., jakaś lista
- jeśli aktualna warstwa ma któreś ze wskazanych klawiszy - mają świecić.
- można to potraktować jako wiele tokenów, każdy token == jeden LED, ale wolę jakąś grupę/listę

### use case 3

Tego kodu jeszcze nie ma, się napisze.

Wskaźnik baterii. Niech będzie, że na cztery LEDy.

- Odpowiedzialnością programisty jest wskazanie: które to są. pobiera cztery tokeny
- tutaj przypisanie nie jest do keycode, a do jakiegoś fizycznego klawisza `g_led_config.matrix_co[row][col];`
- Program mapuje sobie jakiś keycode `SHOW_BATTERY`, wybiera który token ma się aktywować i niezależnie od warstwy - ma
  się zaświecić
- Oczywiście - logika jest gdzieś w userspace, rgb_state_machine ma dać API do realizacji
- Tutaj nie ma "aktualnej warstwy", bo `[row][col]` - token jest przypisany do fizycznego klawisza, nie do keycode
- Jest potencjał na wiele LEDów, ale chyba nie ma co robić overcoding, w tym trybie wystarczy jeden token == jeden LED

### use case 4

Krótkie podświetlanie klawiszy w czasie nagrywania makra

- jedne token, zmienny LED.
- user wciska klawisz, jego współrzędne są w event, z event wyciągamy `[row][col]` i świecimy
- Zmienny LED można potraktować jako tryb specjalny - że tylko jeden klawisz.
- Jest potencjał na więcej LEDów - jakaś heatmapa, albo animacja, że jasno świeci wciśnięty, a sąsiednie słabiej, sam
  nie wiem. To by wymagała jakiegoś callbacka, żeby z `[row][col]` wyliczać sąsiadów, a tych sąsiadów na brzegach może
  nie być, albo - czy kursor jest sąsiadem shifta, skoro między nimi jest odstęp, więc chyba nie

### 2.1. Token jako podstawowa jednostka API

Koncepcyjnie podobne do tokenów w `led_state_machine`

Publiczne operacje zmieniające stan wskazania adresowane są przez token, nie przez keycode ani LED index. Token
identyfikuje jedną niezależną state machine. Klient alokuje token, definiuje jego cele i następnie steruje jego stanem.

Własności tokenu:

- selektor lub zbiór selektorów klawiszy;
- binding mode;
- stan widoczności i jego parametry czasowe;
- definicja koloru lub animacji kolorystycznej;
- stan wykonania animacji;
- rozwiązany zbiór fizycznych LED-ów, jeżeli implementacja wykorzystuje cache.
- tokeny są immutable, nie przewiduje się kasowania tokenów, zwalniania tokenów itp. Token raz przydzielony jest aktywny
  przez cały lifetime klawiatury
- maksymalna liczba tokenów ustalony na etapie kompilacji przez `#define`

Token nie reprezentuje konkretnego LED-a. Może w danej chwili kontrolować zero, jeden lub wiele LED-ów (do dyskusji, jak
będzie mowa o grupach LEDów). Brak aktualnego dopasowania nie jest błędem alokacji i sam w sobie nie dezaktywuje tokenu
(nie sądzę, żeby taka sytuacja mogła zajść).

Relacja token–LED jest many-to-many:

- jeden token może kontrolować grupę funkcyjną klawiszy;
- jeden LED może być celem wielu tokenów;
- zbiór LED-ów może się zmieniać wraz ze zmianą warstw lub selektora;
- konflikt dotyczący jednego LED-a nie może pozbawiać tokenu kontroli nad pozostałymi LED-ami.

W istniejącym `led_state_machine` tokeny są alokowane raz, mają wartość NONE i nie są zwalniane.

- `led_state_machine` jest to dobry punkt wyjścia dla nowego API; chyba ten pomysł trzeba zachować.
- Nie przenosić automatycznie mechanizmu reserved slots (w `led_state_machine` było kilka fizycznych LEDów, tutaj mamy
  jedną pulę wszystkich klawisz i jedną RGB_MATRIX)

### 2.2. Keycode jako podstawowy sposób definiowania celów

Podstawą selektora jest pełny 16-bitowy keycode QMK. Moduł sam odnajduje wszystkie fizyczne pozycje, którym odpowiada
dany keycode, i wszystkie wynikające z nich LED-y.

Obsługiwane przypadki:

- pojedynczy keycode, np. `KC_ENT`;
    - jawna kolekcja keycodes, np. {`MS_BTN2`, `MS_BTN3`, `RA_DRAG_ENT`}, albo {`RM_NEXT`, `RM_PREV`, `RM_HUEU`,
      `RM_HUED`};
- pomocnicze adresowanie fizyczną pozycją `(row, col)` / `keypos_t` oraz pozycją z `keyrecord_t` (`record->event.key`).

Kilka wystąpień tego samego keycode oznacza podświetlenie wszystkich dopasowanych klawiszy. Nakładające się selektory
nie powinny powodować wielokrotnej obsługi tego samego LED-a w obrębie jednego tokenu.

### 2.3. Binding mode

Tryb przypisania określany podczas inicjalizacji/alokacji tokenu. Dwa tryby:

**FIXED:** cele są związane z fizycznymi pozycjami na klawiaturze. Selektor keycodes zostaje rozwiązany w określonym
kontekście keymapy, po czym wynik jest niezależny od późniejszych zmian warstw. Dla selektora keycodes trzeba
jednoznacznie określić warstwę źródłową lub inny kontekst początkowego rozwiązywania. Fizyczna pozycja jest naturalnie
stała.

**ACTIVE_LAYER:** cele odpowiadają aktualnie obowiązującym keycodes. Przy zmianie aktywnych warstw token może uzyskać
nowe LED-y lub stracić dotychczasowe. Nie musi przy tym zmieniać swojego stanu czasowego.

Rekomendowana semantyka ACTIVE_LAYER to efektywna keymapa QMK: pełny stos `layer_state` i `default_layer_state`, wraz z
obsługą `KC_TRNS`. `KC_NO` nie jest transparentny.

Nie dekodować automatycznie tap-hold, mod-tap ani layer-tap do podstawowego keycode: selekcja pełnego keycode jest
wystarczająca.

### Result value

Jeśli allokacja tokenu się nie powiedzie, trzeba zwrócić konkretną wartość. Dzięki temu caller będzie mógł
zaimplementować jakiś fallback na fizyczne LEDy, sam fallback jest out of scope.

## 3. Kontrakt renderowania i arbitraż

### 3.1. Transparentność nie jest kolorem

To najważniejsze wymaganie modułu.

W dowolnym momencie token może:

- dostarczyć kolor RGB do wyrenderowania;
- nie dostarczyć żadnego koloru (transparentność, brak nadpisania).

`(0, 0, 0)` jest poprawnym, jawnym kolorem RGB. Nie jest synonimem OFF, braku efektu ani transparentności. Wewnętrzny
wynik renderowania powinien oddzielać obecność koloru od jego wartości, np. przez status boolean i kolor.

OFF nie renderuje niczego. Ciemna faza BLINK również nie renderuje niczego. Po zakończeniu FLASH token jest
transparentny. Animacja z V=0 nadal dostarcza kolor, jeżeli token jest widoczny.

Jeżeli żaden token nie renderuje danego LED-a, LED pozostaje pod kontrolą naturalnego efektu RGB Matrix. Moduł nie ma
kasować tła ani odtwarzać kolorów samodzielnie. Nie stosować `rgb_matrix_set_color_all(0, 0, 0)` jako mechanizmu
fallbacku.

### 3.2. Kolizje

- W `led_state_machine` arbitraż kilku tokenów na jednym fizycznym LED był realizowany przez `or`.
- W `rgb_state_machine` taki `or` nie ma sensu - dla oka 'or' żółtego i niebieskiego do zielonego nie ma sensu, człowiek
  tego nie sumuje. Tutaj wygrywa któryś, ale nie ma znaczenia, który. Nie ma co bawić się z priorytetem - wygrywa któryś
  token, który nie generuje transparentnego.

Arbitraż jest per LED, nie per token. Wystarczy
deterministyczne rozstrzygnięcie, np. ostatni widoczny token w kolejności alokacji wygrywa. Dokładna kolejność jest
decyzją implementacyjną, którą należy udokumentować.

| Token A                      | Token B     | Oczekiwany wynik dla wspólnego LED-a |
|------------------------------|-------------|--------------------------------------|
| Transparent                  | Transparent | Naturalna animacja QMK               |
| Kolor A                      | Transparent | Kolor A                              |
| Transparent                  | Kolor B     | Kolor B                              |
| Kolor A                      | Kolor B     | Jeden z kolorów, deterministycznie   |
| Jawne RGB(0,0,0)             | Transparent | RGB(0,0,0)                           |
| BLINK w fazie transparentnej | Kolor B     | Kolor B                              |

Nieaktywny token nigdy nie przeszkadza aktywnemu. Nie mieszać kolorów, nie stosować bitowego OR na składowych RGB. Nie
ma potrzeby arbitrażu między modułem a dowolnym zewnętrznym hookiem indicators; kolejność takich hooków wynika z QMK i
należy ją udokumentować.

### Aktywacje tokenów

Chyba podobne do `led_state_machine`:

- `ON`
- `OFF` - generuje transparentny
- `BLINK` - generuje kolor przez jakiś czas, potem transparentny przez inny czas, loop N razy, potem transparentny
- `FLASH` - generuje kolor przez jakiś czas, potem transparentny przez inny czas, once
- Podobnie jak `led_state_machine` - nie definiujemy "endless", Jak się licznik przy blink skończy, to się skończy, to
  nie jest nieskończona animacja, to jest reakcja na zdarzenia

## 4. Animacja koloru

Animacja może zachodzić wtedy, kiedy token świeci (w poprzednim punkcie to się nazywało "generuje kolor")

Na generowanie koloru trzeba nałożyć animacje. Animacje mogą być immutable, to sprzyja pakowaniu ich do `PROGMEM`. Jak
będę chcieć przełączać między (przykład) migającym żółtym i migającym czerwonym  
to trzeba zdefiniować osobno dwa tokeny animacje migającą żółtą i osobno migającą czerwoną. i sobie będę przełączał między nimi.

Rozdzielić dwa ortogonalne mechanizmy: **visibility state machine** i **color generator**. Nie utożsamiać stanu
widoczności z jasnością.

Animacja nie musi zachodzić. Na przykład - dla case "Krótkie podświetlanie klawiszy w czasie nagrywania makra" - całkiem
niezłe jest  "podświetlanie na czerwono albo inny konkretny kolor".

Chyba dla każdej animacji trzeba określić "szybkość".

### 4.1. Visibility

Podstawowa semantyka operacji, inspirowana `led_state_machine`:

| Operacja | Semantyka                                                  |
|----------|------------------------------------------------------------|
| OFF      | Brak nadpisania                                            |
| ON       | Ciągłe nadpisanie kolorem                                  |
| FLASH    | Nadpisanie przez określony czas, następnie transparentność |
| BLINK    | Naprzemienne nadpisanie i transparentność                  |

Parametry czasu i liczby powtórzeń powinny być dostępne bez tworzenia osobnego tokenu dla każdego błysku. Zachowanie
przy przerwaniu lub ponownym uruchomieniu operacji i wartości graniczne wymagają jawnego kontraktu. Warto przyjrzeć się
istniejącemu API `led_state_machine` przed zaprojektowaniem podpisów funkcji.

### 4.2. Color generator: interpolowana paleta HSV

Inspiracja: [PaletteFx: Add more colors to your keyboard](https://getreuer.info/posts/keyboards/palettefx/index.html), sekcja "Make your own palettes"

Kolor nie musi być stały, a animacja nie musi dotyczyć wyłącznie V. H, S i V mogą zmieniać się równocześnie. Paleta jest
uporządkowanym zbiorem punktów kontrolnych HSV, próbkowanych jako funkcja czasu. Interpolacja między nimi pozwala opisać
m.in. stały kolor, przejścia kolorystyczne, pulsowanie, zmianę nasycenia i cykliczne animacje barwy.

Proponowana reprezentacja pierwszej wersji: tablica standardowych QMK `hsv_t` o długości co najmniej 1. Jeden punkt
oznacza stały kolor. Więcej punktów definiuje przebieg interpolowany. Nie narzucać 16 punktów kontrolnych ani kompresji
składowych S/V.

Palety mogą być definiowane jako `static const` i przechowywane poza mutable state; zapewnić poprawny odczyt na
wspieranych platformach QMK, również tam, gdzie dostęp do flasha różni się od RAM. Jeśli API przechowuje wskaźnik
zamiast kopiować dane, jawnie udokumentować wymagany lifetime.

Do ustalenia w projekcie API:

- okres przebiegu, jednorazowe odtworzenie i powtarzanie;
- czy punkty są równomiernie rozłożone w czasie (rekomendacja na start: tak);
- zachowanie na końcu palety i na granicy cyklu;
- zachowanie fazy koloru w transparentnej części BLINK i po zmianie warstwy;
- kierunek interpolacji H na cyklicznej osi 0–255 (rekomendacja: najkrótszy łuk; świadomie zdefiniować przypadek
  odległości 128 i pełne obroty);
- wpływ globalnej jasności RGB Matrix na funkcyjny kolor; nie omijać niejawnie limitu bezpieczeństwa jasności danej
  klawiatury.

Liniowa interpolacja jest wystarczającym punktem wyjścia. Easing, ping-pong, dodatkowe funkcje czasowe lub przesunięcie
fazy per LED mogą być rozszerzeniami, ale nie są jeszcze uzgodnionym zakresem pierwszej wersji. Rekomendowany prosty
model: wspólny kolor i faza dla wszystkich LED-ów jednego tokenu. Wskaźnik baterii o różnych kolorach można złożyć z
kilku tokenów.

### 4.3. Matematyka i inspiracja

Użyć w razie potrzeby istniejącej w upstream QMK biblioteki `lib8tion`, np. operacji interpolacji i skalowania
całkowitoliczbowego. Zweryfikować dokładne API, konfigurację i semantykę funkcji w aktualnym checkout. Własna
implementacja palet i generatora, bez dodatkowych zależności. Nie ma potrzeby osobnego silnika floating-point ani
ręcznego optymalizowania matematyki przed pomiarami.

Inspiracja: Pascal
Getreuer, [PaletteFx: Add more colors to your keyboard](https://getreuer.info/posts/keyboards/palettefx/index.html),
sekcje dotyczące palet i fixed-point math. W README dodać acknowledgement z linkiem. Zaczerpnąć wyłącznie pomysł
interpolowanej palety; nie importować ani kopiować kodu, definicji palet czy API tego modułu. Nie dodawać zależności od
PaletteFx i nie modyfikować go.

## 5. Integracja z QMK

W pierwszej kolejności sprawdzić aktualną dokumentację Community Modules oraz źródła upstream. Moduł musi korzystać z
własnego hooka Community Module, bez przejmowania globalnego `rgb_matrix_indicators_user()` klienta.

Kandydat: `rgb_matrix_indicators_advanced_<module>`; zwykły hook `rgb_matrix_indicators_<module>` również rozważyć,
jeśli daje prostszy i poprawny model renderowania. Sprawdzić generowane hooki, ich dokładne sygnatury, kolejność
względem naturalnego efektu i flushing. W wariancie advanced honorować przedział LED-ów i zapewnić spójność stanu
czasowego przez wszystkie fragmenty klatki. Nie wywoływać drivera ani flush samodzielnie.

Przydatne API upstream:

| API                                          | Cel                                                                                   |
|----------------------------------------------|---------------------------------------------------------------------------------------|
| `keymap_layer_count()`                       | Liczba dostępnych warstw                                                              |
| `keycode_at_keymap_location()` / `_raw()`    | Odczyt keycode dla pozycji i warstwy                                                  |
| `layer_switch_get_layer(keypos_t)`           | Rozwiązanie warstwy efektywnej dla pozycji                                            |
| `layer_state`, `default_layer_state`         | Stan aktywnych i domyślnych warstw                                                    |
| `g_led_config.matrix_co[row][col]`, `NO_LED` | Podstawowe mapowanie fizycznej pozycji na LED                                         |
| `rgb_matrix_map_row_column_to_led()`         | Pełniejsze mapowanie, potencjalnie wiele LED-ów na pozycję; sprawdzić kontrakt bufora |
| `rgb_matrix_set_color()`                     | Nadpisanie koloru LED-a                                                               |
| `hsv_to_rgb()`                               | Konwersja do RGB                                                                      |
| QMK timer API                                | Czas animacji z obsługą przepełnienia licznika                                        |

Nie wyznaczać LED index jako `row * MATRIX_COLS + col`. Sprawdzać granice pozycji i LED index, ignorować pozycje bez
LED-ów. Przyjąć QMK jako źródło mapowania sprzętowego, bez tabel specyficznych dla modeli klawiatur.

### 5.1. Cache i aktualizacja mapowania

Nie przeszukiwać całej keymapy przy każdej klatce tylko po to, aby rozwiązać niezmienione selektory.

- FIXED: rozwiązać przy inicjalizacji/przypisaniu selektora.
- ACTIVE_LAYER: przeliczyć przy rzeczywistej zmianie aktywnego/default layer state lub zmianie selektora.
- Zmiana koloru lub fazy animacji nie wymaga ponownego rozwiązywania mapowania.

Możliwe rozwiązanie: cache LED-ów, np. bitmapa rozmiaru wynikającego z `RGB_MATRIX_LED_COUNT`. Przy zmianie warstwy
invalidacja i przeliczenie w odpowiednim momencie. Pamiętać, że hook zmiany warstwy może być wywołany przed zapisaniem
ostatecznego globalnego stanu, a kolejne hooki mogą zmienić przekazany stan. Porównanie rzeczywistego stanu warstw z
poprzednim podczas renderowania jest dopuszczalną, prostą alternatywą. Nie wprowadzać skomplikowanego schedulera ani
niezmierzonego tuningu.

Runtime remapping przez Dynamic Keymap/VIA nie jest wymaganiem aktualnego userspace. Nie obiecywać jego automatycznej
obsługi. Jeżeli cache go nie wspiera, wyraźnie opisać ograniczenie; jawna invalidacja przez klienta jest potencjalnym
rozszerzeniem. Użyć odpowiedniego API introspection zależnie od przyjętej semantyki statycznej/dynamicznej.

### 5.2. Wyłączone RGB Matrix

Zachować standardowe zachowanie `RM_TOGG`, suspend i innych mechanizmów wyłączających RGB Matrix. Jeżeli QMK nie
wywołuje indicators, moduł nie renderuje. Nie włączać RGB automatycznie, nie emulować RM_TOGG flagą, nie podmieniać
animacji na czarne tło.

Opcjonalna sygnalizacja fizycznym status LED-em w przypadku wyłączenia RGB należy do userspace, nie do
`rgb_state_machine`. Nie dodawać zależności od `led_state_machine`. Zachowanie czasu animacji w okresie, gdy RGB Matrix
jest wyłączone, należy określić; rekomendacja to upływ czasu niezależny od renderowania, bez wznawiania
przeterminowanych błysków.

## 6. Przypadki użycia i granice zakresu

### Chat Mode

Token dla `KC_ENT`, ACTIVE_LAYER. Gdy `chat_mode_is_active()`, userspace aktywuje zielone wskazanie; gdy tryb jest
nieaktywny, token jest transparentny. Jeśli na danej warstwie fizyczny Enter ma inną funkcję, token nie powinien go
nadpisywać. Gdy Enter nadal działa przez transparentność, obowiązuje semantyka efektywnej keymapy.

Dodatkowy błysk przy Shift+Enter jest możliwy przez drugi token i wykrycie zdarzenia w userspace. W aktualnej integracji
przydatny może być `pre_process_record_user()`, ponieważ zdarzenie może zostać skonsumowane przez inny moduł. Nie
umieszczać tej logiki w `rgb_state_machine`.

### Drag Lock

Osobny token, np. dla `RA_DRAG_ENT`, z własnym kolorem i stanem. Może wskazywać ten sam fizyczny LED co Chat Mode.
Nieaktywny token nie kasuje aktywnego. Konkretne keycodes i kolory należą do userspace.

### RGB controls

Na warstwie funkcyjnej userspace przypisuje grupy keycodes według funkcji (effect, hue, brightness, saturation, speed).
Moduł odnajduje pozycje na bieżącej warstwie i renderuje odpowiednie kolory. Brak tokenu pozostawia naturalną animację;
nie wygaszać pozostałych klawiszy globalnie.

### Inne możliwości

Sygnalizacja nagrywania dynamic macro lub innych funkcji przez wskazanie odpowiednich keycodes. Wszystkie integracje
pozostają po stronie klienta; brak hard dependencies na `chat_mode`, `secrets`, `help`, `led_state_machine` i inne
moduły.

## 7. Projekt API i zasoby — decyzje dla agenta

Przed implementacją przedstawić spójne API, zgodne z konwencją `led_states_*`, ale z własnym namespace `rgb_states_*`
lub `rgb_state_machine_*` (dokładne nazwy do uzgodnienia).

API powinno obejmować alokację tokenu wraz z binding mode, definiowanie celów, ustawianie koloru/palety i operacje
widoczności. Rozważyć warianty convenient/default i explicit timing analogiczne do istniejącego modułu. Określić sposób
zgłaszania wyczerpania pojemności, nieważnych selektorów, pustej palety, nieprawidłowego czasu oraz obsługi NONE. Nie
wprowadzać cichej częściowej rejestracji bez udokumentowanej semantyki.

Rekomendacja: ograniczona, konfigurowalna pojemność i statyczna alokacja, bez obowiązku korzystania z heap. Nie narzucać
konkretnych rozmiarów struktur ani limitów na podstawie wcześniejszych ilustracyjnych szacunków.

Baseline aktualnego firmware, przed modułem (K1 V6):

| Parametr             |  Wartość |
|----------------------|---------:|
| Nominalny flash      |  256 KiB |
| Download block size  | 61 092 B |
| Nominalny SRAM       |   36 KiB |
| `chCoreGetStatusX()` | 16 856 B |

Ostatnia wartość oznacza wolną pamięć core allocator, nie kompletną miarę wolnego RAM ani stack high-water mark. Nie
jest wymaganym elementem samego modułu. Nie ma obecnie przesłanek do kompresji palet lub bit-packingu struktur; bitmapa
do naturalnej reprezentacji zbioru LED-ów to odrębna decyzja.

Zmierz rozmiar i pamięć po implementacji. W razie potrzeby zmierz scan rate/czas renderowania. W README i opisach
projektu nie deklaruj wydajności, niskiego overheadu ani innych zalet wydajnościowych bez pomiarów.

## 8. Kryteria akceptacji

1. Jeden token adresujący keycode występujący w kilku pozycjach steruje wszystkimi odpowiadającymi LED-ami.
2. Zakres i jawna kolekcja keycodes dają prawidłowe zbiory LED-ów; pokrywające się selektory nie dublują celów.
3. FIXED zachowuje fizyczne przypisanie po zmianie warstwy. ACTIVE_LAYER poprawnie zmienia cele przy zmianie warstw,
   także z `KC_TRNS`, `KC_NO` oraz zmianą default layer.
4. Zmiana selektora powoduje aktualizację przypisania, jeżeli wspierana jest mutacja selektorów.
5. Dwa tokeny mogą wskazywać ten sam LED; OFF lub transparentna faza BLINK jednego nie przeszkadza drugiemu. Kolizja
   dwóch widocznych tokenów jest deterministyczna. Pozostałe LED-y każdego tokenu pozostają niezależne.
6. Jawny kolor RGB(0,0,0) jest różny od transparentności. Gdy wszystkie tokeny są transparentne, naturalny efekt RGB
   Matrix pozostaje bez zmian.
7. FLASH kończy się zgodnie z kontraktem. BLINK nie wymaga blokowania wykonania. Animacja HSV poprawnie obsługuje jeden
   punkt, wiele punktów, granice okresu, przepełnienie timera i zawijanie Hue.
8. Token bez dopasowania nie powoduje błędu renderowania. Pozycja bez LED-a, nieprawidłowy indeks i wyczerpanie
   pojemności są obsłużone zgodnie z API.
9. RM_TOGG wyłącza RGB i moduł nie próbuje go ponownie włączać. Suspend/wakeup nie powoduje niezamierzonych efektów.
   Zachowanie po ponownym włączeniu jest udokumentowane.
10. Moduł kompiluje się i działa samodzielnie z upstream QMK i RGB Matrix, bez pozostałych modułów. Integracja userspace
    nie wymaga zmian w upstream ani ingerencji w naturalne animacje.
11. Testy integracyjne na rzeczywistej klawiaturze potwierdzają Chat Mode, Drag Lock, grupy klawiszy funkcyjnych i
    współpracę z naturalnym efektem RGB. Przykład baterii wystarczy przetestować syntetycznie, bez tworzenia
    rzeczywistej integracji baterii.
12. README opisuje API, przykłady, binding, transparentność, arbitraż, ograniczenia i źródło inspiracji. Żadne
    niezmierzone twierdzenia o wydajności.

## 9. Zalecana kolejność prac

1. Przeczytać aktualne `led_state_machine.h`, implementację i metadata modułu oraz konwencje w organizacji.
2. Zweryfikować aktualne upstream QMK API i lifecycle hooków Community Modules.
3. Zaproponować publiczne API i rozstrzygnąć otwarte decyzje semantyczne przed rozbudową implementacji.
4. Zaimplementować tokeny, selektory, FIXED/ACTIVE_LAYER oraz transparentny renderer ze stałym kolorem.
5. Dodać czasowe operacje widoczności i generator interpolowanych palet HSV.
6. Przeprowadzić testy, następnie zintegrować istniejące lokalne proof of concept dla Chat Mode/Drag Lock z userspace.
7. Przygotować README, zaktualizować `future_plans.md` pomiary (głównie pamięć RAM)

Konwencje: kod i identyfikatory po angielsku, kod bez komentarzy; publiczne kontrakty wyjaśniać w README. Nie dodawać
abstrakcji ani infrastruktury, dla których nie ma obecnie przypadku użycia. Licencja już jest (BSL-1.0)

## 10. Źródła techniczne i nadrzędność specyfikacji

- https://github.com/jb-qmk/led_state_machine/blob/main/led_state_machine.h
- https://github.com/jb-qmk/qmk/blob/main/future_plans.md
- https://docs.qmk.fm/features/community_modules
- https://docs.qmk.fm/features/rgb_matrix
- https://github.com/qmk/qmk_firmware/blob/master/quantum/rgb_matrix/rgb_matrix.h
- https://github.com/qmk/qmk_firmware/blob/master/quantum/keymap_introspection.h
- https://github.com/qmk/qmk_firmware/blob/master/quantum/action_layer.h
- https://getreuer.info/posts/keyboards/palettefx/index.html

Aktualnie opublikowany `future_plans.md` zawiera starszą koncepcję `key_lights`, w tym automatyczne wygaszanie
pozostałych klawiszy. Ta specyfikacja odzwierciedla późniejszą decyzję: nowa nazwa `rgb_state_machine`, token-based API,
brak niejawnego wygaszania oraz transparentna nakładka.

Nie weryfikowano kompilacji ani nie wykonywano zmian w repozytoriach podczas przygotowywania tej specyfikacji. Dokładne
sygnatury przyszłego API, rozmiary buforów i zachowanie przypadków oznaczonych jako otwarte wymagają uzgodnienia.

## Ważne

Żadnych commitów ani pushów do repozytorium, tym zajmuje się właściciel


