# Game Description

## 1. Opis Ogólny i Cel Projektu
Głównym celem projektu jest wytworzenie dwuwymiarowej (2D) wieloosobowej gry sieciowej z widokiem z góry (Top-Down Shooter). Projekt skupia się na implementacji wydajnej architektury sieciowej client-server, ze szczególnym uwzględnieniem mechanizmów synchronizacji stanu gry, płynności rozgrywki oraz ograniczenia opóźnień sieciowych (lagów) poprzez predykcję po stronie klienta oraz rekonsyliację serwera.

## 2. Przepływ Użytkownika i Struktura Lobby (UI Workflow)
Architektura interfejsu oraz przepływu stadiów gry opiera się na następujących ekranach i stanach:

1. Uruchomienie i Połączenie (Enter Game + Connect to Server):
   - Nawiązanie bezpiecznego połączenia z serwerem głównym.
2. Menu Główne (Main Menu):
   - Wyświetlanie ikony / profilu gracza.
   - Tworzenie lub dołączanie do istniejących pokoi/lobby.
   - Lista dostępnych gier.
3. Ekran Rozpoczynania Gry (Starting Game Screen):
   - Dołączenie do kolejki serwera.
   - Automatyczny przydział do drużyn przez serwer (Przydział losowy z uwzględnieniem “party” graczy).
4. Wybór Postaci (Champion Select Screen):
   - Wybór bohatera z dostępnej listy.
   - Podgląd członków drużyny w czasie rzeczywistym.
   - Odliczanie czasu do startu meczu.
5. Ekran Rozgrywki (Game Screen):
   - Główna pętla mechaniki gry (poruszanie, strzelanie, modyfikatory).
   - Detekcja warunków zakończenia gry.
6. Ekran Podsumowania (Post Game Screen):
   - Wyświetlanie listy graczy oraz statystyk meczu.
   - Przycisk opuszczenia gry / powrotu do menu.

## 3. Szczegółowy Opis Rozgrywki (Gameplay Loop & Mechanics)

Rozgrywka opiera się na dynamicznej walce na zamkniętej dwuwymiarowej arenie, łączącej zręcznościową mechanikę strzelanki z elementami progresji postaci w czasie rzeczywistym (rozwój statystyk wewnątrz pojedynczej sesji).

### 3.1. Przebieg Sesji i Cykl Meczu

Każda rozgrywka stanowi niezależną instancję po stronie serwera i przebiega według ścisłego cyklu:

1. **Konfiguracja w Pokoju (Party Room):** Przed rozpoczęciem rozgrywki gracz przebywa w Pokoju – samodzielnie lub razem ze znajomymi, którzy do niego dołączyli. Z poziomu Pokoju wybierany jest jeden z czterech trybów gry oraz inicjowane jest dołączenie do kolejki meczowej dla wszystkich członków grupy.
2. **Oczekiwanie w Poczekalni (Lobby):** Po wybraniu trybu w Pokoju, serwer przenosi gracza (lub całą grupę) do poczekalni odpowiedniego trybu i uruchamia licznik czasu oczekiwania na rozpoczęcie meczu. W tym czasie do sesji dołączają pozostali gracze (indywidualnie lub z innych Pokoi) aż do osiągnięcia limitu miejsc lub wyzerowania licznika.
3. **Faza Wyboru Klasy (Champion Select):** Po upływie czasu oczekiwania w lobby, serwer blokuje możliwość dołączania nowych graczy i przenosi uczestników do ekranu wyboru postaci. W trybach drużynowych serwer automatycznie przydziela graczy do zespołów, traktując osoby z jednego Pokoju jako nierozłączną drużynę, oraz synchronizuje podgląd wyborów sojuszników w czasie rzeczywistym. Każdy gracz wybiera klasę startową determinującą jego bazowe parametry oraz typ broni.
4. **Start Rozgrywki i Reset Stanu:** Wszyscy gracze rozpoczynają mecz na 1. poziomie doświadczenia z bazowymi statystykami wybranej klasy, bez przenoszenia postępów z poprzednich gier. Zapewnia to równe szanse na starcie każdej sesji.
5. **Faza Aktywnej Gry:** Gracze poruszają się po arenie, gromadzą punkty doświadczenia, rozwijają swoje statystyki oraz eliminują przeciwników zgodnie z zasadami wybranego trybu.
6. **Zakończenie Meczu:** Po spełnieniu warunku zwycięstwa (limit punktów, upływ czasu lub eliminacja wszystkich przeciwników) serwer zatrzymuje główną pętlę rozgrywki, zapisuje wyniki i przesyła do klientów pakiet podsumowujący mecz. Po opuszczeniu ekranu podsumowania gracze wracają do swojego Pokoju, zachowując skład grupy ze znajomymi.

### 3.2. Mechanika Progresji i Rozwoju Postaci

Kluczowym elementem pętli rozgrywki jest zdobywanie doświadczenia (XP) i dynamiczne modyfikowanie parametrów postaci w trakcie trwania meczu:

* **Źródła Doświadczenia (XP):**
  * Niszczenie neutralnych obiektów środowiskowych generowanych proceduralnie przez serwer na mapie (przeszkód, kryształów lub celów o zróżnicowanej wytrzymałości i wartości punktowej).
  * Zbieranie przedmiotów/kul doświadczenia wypadających ze zniszczonych obiektów oraz zlikwidowanych graczy.
  * Zadawanie obrażeń i eliminacja przeciwników.
* **System Poziomów i Punktów Umiejętności:** Przekroczenie kolejnych progów doświadczenia powoduje awans na wyższy poziom i przyznanie punktu umiejętności (Skill Point).
* **Dystrybucja Statystyk:** Gracz w dowolnym momencie rozgrywki może wydać zdobyte punkty umiejętności, wysyłając do serwera żądanie ulepszenia wybranej cechy. Dostępne statystyki obejmują:
  * Maksymalne punkty zdrowia (Max HP) oraz szybkość ich regeneracji,
  * Prędkość poruszania się postaci,
  * Obrażenia zadawane przez pociski,
  * Szybkostrzelność (przeładowanie) oraz prędkość lotu pocisków,
  * Penetrację / wytrzymałość pocisków (zdolność do przebijania obiektów i pocisków wroga).
* **Autorytet Serwera:** Każde przydzielenie punktu jest walidowane po stronie serwera (weryfikacja dostępnej puli punktów oraz maksymalnego poziomu danej statystyki), a zaktualizowane mnożniki są natychmiast uwzględniane w obliczeniach ruchu, detekcji kolizji oraz zadawanych obrażeń.

### 3.3. System Klas Postaci

Przed rozpoczęciem meczu gracz wybiera jedną z dostępnych klas postaci, co definiuje jego styl gry oraz rolę w zespole:

* **Klasa Zbalansowana (np. Strzelec / Assault):** Standardowa szybkostrzelność, średni zasięg i mobilność. Uniwersalna do zdobywania doświadczenia i walki na średnim dystansie.
* **Klasa Ciężka (np. Niszczyciel / Heavy):** Wysoka bazowa pula zdrowia i duże obrażenia pojedynczego strzału kosztem niższej prędkości poruszania się i wolniejszego przeładowania.
* **Klasa Szybka (np. Zwiadowca / Sniper / Rapid):** Zwiększona mobilność oraz wysoka prędkość pocisków lub szybkostrzelność przy niższej wytrzymałości własnej.

Na wyższych poziomach doświadczenia gracz może również uzyskać dostęp do ewolucji klasy, zmieniającej układ luf i wzorzec wystrzeliwanych pocisków.

---

## 4. Tryby Gry (Game Modes)

Architektura serwera obsługuje cztery podstawowe tryby rozgrywki, różniące się strukturą drużyn, mechaniką odradzania (respawnu) oraz warunkami zwycięstwa:

| Tryb Gry | Struktura | Odradzanie (Respawn) | Warunek Zwycięstwa |
| :--- | :--- | :--- | :--- |
| **Deathmatch (DM)** | Każdy na każdego (FFA) | **Tak** (po krótkim czasie oczekiwania) | Osiągnięcie limitu punktów za likwidacje lub najwyższy wynik po upływie czasu meczu. |
| **Team Deathmatch (TDM)** | Dwie drużyny | **Tak** (w strefach odradzania drużyny) | Osiągnięcie łącznego limitu likwidacji przez drużynę lub wyższy wynik drużynowy na koniec czasu. |
| **Last Man Standing (LMS)** | Każdy na każdego (FFA) | **Nie** (eliminacja definitywna) | Przetrwanie jako ostatni żywy gracz na arenie. |
| **Last Team Standing (LTS)** | Dwie drużyny | **Nie** (eliminacja definitywna) | Wyeliminowanie wszystkich członków drużyny przeciwnej. |

### Charakterystyka Mechanik w Trybach

1. **Tryby z Odradzaniem (Deathmatch / Team Deathmatch):**
   * Nastawione na ciągłą akcję i walkę o dominację na mapie.
   * Po śmierci gracz odradza się po upływie zdefiniowanego czasu (3–5 sekund) w bezpiecznym punkcie wyznaczonym przez serwer (z dala od przeciwników).
   * Kara za śmierć obejmuje utratę części zgromadzonego poziomu/doświadczenia (co zapobiega całkowitemu zdominowaniu serwera przez jednego gracza i zachęca do ostrożnej gry), przy jednoczesnym zachowaniu zdobytych punktów meczowych.
   * W trybie Deathmatch członkowie jednego Pokoju rywalizują indywidualnie przeciwko sobie, natomiast w Team Deathmatch przydzielani są do wspólnej drużyny.
2. **Tryby Eliminacyjne (Last Man Standing / Last Team Standing):**
   * Nastawione na taktyczne zbieranie zasobów w początkowej fazie i ostrożne starcia w fazie końcowej.
   * Brak odradzania – po utracie wszystkich punktów zdrowia gracz przechodzi w tryb obserwatora (Spectator Mode) do momentu rozstrzygnięcia meczu.
   * W celu wymuszenia konfrontacji i uniknięcia przedłużania rozgrywki, arena posiada mechanizm stopniowego zawężania bezpiecznej strefy (lub zagęszczania obiektów w centrum mapy) wraz z upływem czasu.
