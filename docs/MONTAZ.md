# Montaż: ESP32 + KAmod CAN + LM2596 w Peugeocie 207

Schemat: `schemat_koncowy.png` (źródło: `schemat_koncowy.svg`). Skręcanie pary CAN: `skrecanie_can.png`.

## Połączenia

| Z | Do | Przewód |
|---|---|---|
| ACC +12 V (czerwony z Raise) | bezpiecznik 2 A, potem LM2596 IN+ | FLRY-B 0,75 czerwony, odgałęzienie lutem |
| GND (czarny z Raise) | LM2596 IN− | FLRY-B 0,75 czarny, odgałęzienie lutem |
| LM2596 OUT+ (5,0 V) | ESP32 5V (VIN) | jumper |
| LM2596 OUT− | ESP32 GND i KAmod GND | jumpery |
| ESP32 3V3 | KAmod VCC | jumper |
| ESP32 GPIO15 | KAmod TX | jumper |
| ESP32 GPIO18 | KAmod RX | jumper |
| KAmod CANH | CAN-H auta | skręcona para ≤ 30 cm, odgałęzienie lutem |
| KAmod CANL | CAN-L auta | j.w. |

Terminator 120 Ω na KAmod zostaje wyłączony. CAN odgałęziaj na parze do dekodera Raise, nie przecinaj przewodów.

Piny quadlock Part A wg pinouts.ru (niepotwierdzone, zweryfikuj multimetrem): CAN-H = A10, CAN-L = A13, masa = A16.
Kolory przewodów i pinu ACC strona nie podaje. ACC ma mieć 12 V tylko przy włączonym zapłonie (Raise może go trzymać do ok. 30 min po wyłączeniu).

### Wpięcie w CAN

1. Znajdź skręconą parę idącą do wtyczki dekodera Raise (na wiązce Raise często opisana CAN-H / CAN-L). Jeśli brak opisu, użyj pinów quadlocka podanych wyżej.
2. Sprawdź multimetrem:
   - zapłon włączony, względem masy: CAN-H ok. 2,5–3,5 V, CAN-L ok. 1,5–2,5 V;
   - auto wyłączone, akumulator odpięty: między H a L ok. 60 Ω (szyna ma terminację, więc terminator na KAmod wyłączony).
3. Odgałęzienie lutem + koszulka termokurczliwa, bez długiego zdejmowania izolacji. Bez szybkozłączek typu „scotchlock”.
4. Masa KAmod i ESP32 wspólna z masą auta (A16 lub masa w wiązce Raise).
5. Pierwszy test na tymczasowych przewodach, `TEST_MODE` wyłączony. Sprawdź, czy dalej działają przyciski przy kierownicy i komunikaty na wyświetlaczu (możliwy konflikt z Raise na 0x3E5).

## Kolejność

1. LM2596 poza autem: 12 V na wejście, bez obciążenia, ustaw 5,0 V na wyjściu (multimetr), odłącz.
2. Zapłon wyłączony. Zlutuj ACC (przez oprawkę bezpiecznika) i masę. Bezpiecznika jeszcze nie wkładaj.
3. Zlutuj skręconą parę CAN. Zmierz, że ACC ma 12 V tylko przy zapłonie, a masa ma ciągłość do karoserii.
4. Zmontuj w obudowie wszystko po stronie 5 V i 3,3 V.
5. Włóż bezpiecznik 2 A, włącz zapłon. ESP32 uruchamia sieć WiFi „PSA display AP” (hasło w `Config.h`).

Gdy nic nie działa: zamień CANH z CANL, potem TX z RX. Przy wgrywaniu przez USB odłącz 5 V z przetwornicy.

## Obudowa

Pliki STL w `hardware/enclosure/`. Dół drukować otworem do góry, pokrywę lipem do góry, PETG albo ASA, bez podpór.
Szczegóły i parametry modelu Fusion: sekcja „Obudowa” w `CLAUDE.md`. Plik Fusion nie jest w repo.
Do LM2596 4 śrubki M3 × 6 (samogwintujące). ESP32 i KAmod na taśmie dwustronnej piankowej, nie na kleju na gorąco.
