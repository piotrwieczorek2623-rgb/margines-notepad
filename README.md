# Margines

Margines to lokalna aplikacja desktopowa do notatek, map myśli i diagramów. Płótno jest ciągłe, a podział na strony powstaje dopiero przy eksporcie. Interfejs jest po polsku.

## Kompilacja i uruchomienie

Wymagane są kompilator C++20, CMake 3.21+ oraz Qt 6.4+ z modułami Widgets i Concurrent. Testy korzystają z Qt Test. Moduł Qt SVG umożliwia wektorowy import SVG. WEBP wymaga wtyczki formatów obrazów Qt.

Na Debianie lub Ubuntu zainstaluj pakiety:

```sh
sudo apt install build-essential cmake qt6-base-dev qt6-svg-dev qt6-image-formats-plugins
```

W systemach macOS i Windows można użyć zestawu Qt z instalatora Qt. Jeżeli CMake go nie znajduje, podaj katalog zestawu przez `-DCMAKE_PREFIX_PATH=<ścieżka-do-Qt>`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/margines
```

Z generatorami wielokonfiguracyjnymi podaj także `--config Release` do budowania i `-C Release` do testów. Na macOS plik wykonywalny jest w `build/margines.app/Contents/MacOS/margines`, a na Windows program nazywa się `margines.exe`.

Na Linuksie po kompilacji dodaj polecenie `margines` do `~/.local/bin`. Wykonaj poniższe polecenia z katalogu projektu. Katalog `~/.local/bin` musi być na liście `PATH`.

```sh
mkdir -p "$HOME/.local/bin"
ln -sT "$PWD/margines" "$HOME/.local/bin/margines"
```

Od tej pory `margines` uruchamia aplikację z dowolnego katalogu i otwiera bibliotekę w katalogu projektu. `margines --data-dir /ścieżka/do/biblioteki` otwiera wybraną bibliotekę. Przy bezpośrednim uruchomieniu `./build/margines` domyślnym katalogiem danych jest bieżący katalog roboczy. Pierwsze uruchomienie w pustej bibliotece tworzy edytowalną notatkę z przykładową mapą.

## Interaktywne komórki kodu

Wybierz ikonę kodu na pasku i kliknij płótno. Dwuklik w istniejącą komórkę otwiera edytor. Uruchom bieżącą komórkę skrótem **Ctrl+Enter** lub **Shift+Enter**. **Stop** przerywa program. **↻ Reset Cell** czyści wynik i czas wykonania, zachowując kod. Po kliknięciu poza edytorem możesz przeciągnąć komórkę albo zmienić jej szerokość uchwytem. Dawny statyczny blok „Kod” pozostaje w menu kształtów.

Menu **⋯** pozwala zmienić limit czasu, numerację, skopiować, zwinąć lub wyczyścić wynik. Python ma opcję **Shared Session**. Komórki z tą opcją dzielą zmienne do restartu kernela, zatrzymania wykonywanej komórki współdzielonej lub zmiany notatki. Pozostałe uruchomienia zaczynają się w nowym procesie. Wynik i czas zapisują się w notatce. Eksport PDF uwzględnia także zwinięty wynik.

Wykonywanie wymaga Linuksa z działającym bubblewrap, prlimit i systemowym Pythonem 3. Procesy widzą systemowe narzędzia z katalogu /usr i prywatną przestrzeń tymczasową. Katalog domowy i sieć są odizolowane. Brak izolacji lub narzędzia zatrzymuje uruchomienie. Java korzysta z kompilatora wbudowanego w środowisko Java 11 lub nowsze. Rust wymaga systemowego rustc. Interaktywne wprowadzanie danych ze standardowego wejścia jest wyłączone.

## Diagramy UML

Wybierz **UML** na pasku. Kliknij płótno, aby wstawić obiekt, lub przeciągnij, aby określić jego szerokość. Dwuklik w sekcję otwiera jej edycję. Przełączniki atrybutów i metod pozwalają uprościć klasę. Menu widoczności wstawia symbole na początku bieżącego wiersza.

Relację rysujesz od jednego brzegu do drugiego. Możesz również wskazać początek i koniec osobnymi kliknięciami. Dla kompozycji i agregacji zacznij od obiektu nadrzędnego. Kliknięcie wewnątrz okienka pozwala aplikacji dobrać krawędź automatycznie. Przytrzymaj Shift podczas wybierania końca, aby umieścić go swobodnie.

Zaznacz relację, aby przesunąć końce, węzły, odcinki lub etykiety. Menu **Przebieg relacji** pozwala przełączyć tryb, odwrócić kierunek i dodać punkt na wskazanym odcinku. Dwuklik w relację otwiera ustawienia opisu, ról i krotności.

## Praca na płótnie

- Kliknij dwukrotnie puste miejsce, aby zacząć pisać. Kliknij dwukrotnie obiekt, aby edytować tekst, podpis, kod lub wzór. Pasek edycji udostępnia style, nagłówki, listy, kolor, podświetlenie i symbole. W tabeli można dodawać wiersze i kolumny. Kliknięcie poza blokiem lub Escape kończy edycję.
- Ctrl+V wkleja tekst bez formatowania lub tworzy osobny obiekt graficzny. Ctrl+Shift+V zachowuje obsługiwane formatowanie HTML tekstu. Obrazy można również upuścić z menedżera plików lub wstawić narzędziem zdjęcia.
- Kliknij początek i koniec strzałki. Shift ogranicza kąt do wielokrotności 45°. Zaznacz strzałkę i przeciągnij jeden z uchwytów, aby zmienić jej koniec. Przy włączonych zaczepach kliknięcie wewnątrz obiektu wybiera najbliższy zaczep na jednej z czterech stron. Przebieg, groty, kolor, grubość i kreskowanie są dostępne we właściwościach.
- Przeciągnij uchwyt w prawym dolnym rogu zaznaczonego bloku, aby zmienić jego rozmiar. Obrazy zachowują proporcje. Obrót ustawisz we właściwościach. Zaznaczanie działa kliknięciem, prostokątem lub z klawiszem Shift. Menu kontekstowe zawiera polecenia grupowania, warstw, blokady, wyrównania i rozmieszczania. Ramka ma też polecenie grupowania swojej zawartości.
- Kliknij lub przeciągnij obszar po wybraniu kształtu. Shift wymusza równe wymiary, co pozwala narysować okrąg. Narzędzia rysowania i zakreślacza zapisują każdy gest jako osobny obiekt.
- Wybierz folder przed utworzeniem notatki, aby zapisać ją w tym folderze. Foldery można zagnieżdżać. Wyszukiwanie obejmuje tytuły i ścieżki zapisanych notatek.

| Skrót | Działanie |
| --- | --- |
| V, T, A, L, R, O, P | Kursor, tekst, strzałka, linia, prostokąt, elipsa, rysowanie |
| Escape, Delete | Anulowanie narzędzia lub zakończenie edycji, usunięcie zaznaczenia |
| Ctrl+Z, Ctrl+Shift+Z | Cofnij, ponów |
| Ctrl+D, Ctrl+G, Ctrl+Shift+G | Duplikuj, grupuj, rozgrupuj |
| Ctrl+N, Ctrl+S, Ctrl+E | Nowa notatka, zapis, eksport |
| Ctrl+rolka, spacja i przeciągnięcie | Zoom, przesuwanie widoku |

Na macOS skróty z Ctrl korzystają z Command zgodnie z mapowaniem Qt.

## Zapis i eksport

- Plik `.note` w `notes/` to wersjonowany JSON. Pozycje, style, identyfikatory, geometria, ustawienia płótna i metadane połączeń są częścią dokumentu. Obrazy mają wspólną sekcję zasobów Base64 deduplikowaną sumą SHA-256. Plik można przenieść razem z zawartością.
- Zapis rusza po krótkiej przerwie w edycji i jest wykonywany w tle. `QSaveFile` atomowo zastępuje plik. W `backups/` zostaje poprzednia wersja oraz plik `.recovery`, gdy zapis przerwie się po utrwaleniu migawki. Otwieranie próbuje kolejno migawki odzyskiwania, bieżącej wersji i kopii. Blokada katalogu zapobiega równoczesnym zapisom z dwóch instancji aplikacji. Zmiany oczekujące w pamięci na pierwszy zapis mogą zostać utracone po awarii.
- `PaginationEngine` wyznacza składowe obiektów na podstawie grup i połączeń. Położenie pionowe tych składowych i granice wierszy długiego tekstu wyznaczają dopuszczalne podziały. Puste pasma między stronami można pominąć, a zbyt duże, nierozdzielne fragmenty są proporcjonalnie pomniejszane. Tekst z długich bloków jest emitowany wierszami przypisanymi do konkretnej strony.
- Podgląd pokazuje wszystkie strony i zakresy Y. Można wpisać własne współrzędne Y po przecinku i odświeżyć podgląd. Każda współrzędna jest dopasowywana do najbliższego bezpiecznego podziału, pod warunkiem że mieści się w układzie eksportu. Pliki domyślnie trafiają do `exports/pdf/`. Przy wyłączonym dopasowaniu punktem wyjścia jest skala 0,75 punktu PDF na jednostkę płótna. Zbyt szerokie obiekty i całe nierozdzielne pasma nadal są zmniejszane, by zmieścić zawartość.
- PDF zachowuje wektorową geometrię kształtów i strzałek. Tekst pozostaje zaznaczalny i wyszukiwalny. Zdjęcia rastrowe zachowują postać rastra. Skrajnie wysoka pojedyncza strona jest skalowana do 200 cali ze względu na zgodność z przeglądarkami PDF.

## Architektura

| Moduły | Odpowiedzialność |
| --- | --- |
| `DocumentManager`, `StorageManager` | Model wartościowy, zaczepy, zapis i odczyt danych oraz zasobów |
| `CanvasManager`, `ToolManager` | Widok i scena Qt, niezależne obiekty graficzne, gesty i podgląd narzędzi |
| `SelectionManager`, `HistoryManager` | Grupowanie operacji na zaznaczeniu i historia migawek na `QUndoStack` |
| `PaginationEngine`, `ExportManager` | Plan stron, asynchroniczny podgląd i atomowy zapis PDF |
| `ThemeManager`, `ShortcutManager` | Motywy, rysowane ikony interfejsu i mapowanie skrótów |
| `CanvasObject` i klasy pochodne | Wspólne renderowanie tekstu, grafiki, kształtów i połączeń na ekranie i w PDF |

`resources/` jest przeznaczony na przyszłe zasoby interfejsu. Ikony w obecnej wersji powstają z wektorowych ścieżek rysowanych w kodzie. Import plików, otwieranie, zapis i eksport wykonują pracę w pulach Qt, a scena korzysta z obrazów zdekodowanych w pamięci.

## Zakres i ograniczenia

- Edytor wzorów obsługuje podzbiór zapisu LaTeX, w tym zagnieżdżone indeksy, pierwiastki, ułamki piętrowe i podstawowe symbole. Pełny skład TeX, makra i środowiska matematyczne nie są dostępne.
- Kolorowanie C++, Pythona i JavaScriptu jest leksykalne i obejmuje popularne słowa kluczowe, liczby, napisy i komentarze. Pozycje etykiet strzałek wynikają z przebiegu, a zaczepy nie prowadzą automatycznie połączeń wokół przeszkód.
- Podział wierszowy dotyczy bloków tekstu i kodu bez obrotu. Tabele, tekst obrócony i grupy są traktowane jako całość i w razie potrzeby skalowane. Podgląd ręcznego podziału przyjmuje współrzędne Y zamiast przeciąganych znaczników.
- Prosta biblioteka oferuje foldery i podfoldery tworzone w aplikacji. Przenoszenie istniejących plików między folderami wykonuje się w menedżerze plików przy zamkniętym programie.
- Historia przechowuje do 80 operacji podczas sesji. Automatyczny test setek elementów sprawdza poprawność tworzenia i renderowania sceny. Wynik nie jest pomiarem stałych 60 FPS z dużą biblioteką zdjęć.

## Testy

`tests/workspace.cpp` wykonuje gesty za pomocą Qt Test, sprawdza schowek, połączenia, historię, zapis i odzyskiwanie, formaty zdjęć dostępne w Qt oraz podgląd i eksport PDF. Jeśli dostępne jest `pdftotext`, test sprawdza również kompletność i brak powtórzeń tekstu po paginacji. CTest uruchamia scenę w trybie `offscreen`.
