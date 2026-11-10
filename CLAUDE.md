# CLAUDE.md — PSA display clock (Peugeot 207)

Notatka przekazania projektu do nowej sesji Claude Code. Odpowiadaj po polsku, krótko i konkretnie.

## Cel

Ustawianie godziny (i reszty menu) na oryginalnym wyświetlaczu wielofunkcyjnym w Peugeocie 207
po wymianie fabrycznego radia RD4 na radio Android z CarPlay.

ESP32 tworzy sieć WiFi z captive portalem. Na stronie są przyciski (strzałki, OK, Menu, Esc, Mode),
które ESP32 wysyła na CAN jako naciśnięcia przycisków fabrycznego radia (ramka 0x3E5).
Zegar ustawia się więc tak jak kiedyś przyciskami RD4, przechodząc po menu wyświetlacza.

Projekt bazuje na https://github.com/morcibacsi/PSAWifiDisplayControl (GPL-3.0, ostatni commit z 2021 r.).

## Auto i instalacja

- Peugeot 207, magistrala CAN2004, komfortowy CAN na wtyczce radia (quadlock), 125 kbit/s.
- RD4 wyjęte. Radio Android jest wpięte w oryginalną wiązkę przez dekoder CAN **Raise** (PSA).
- Oryginalny wyświetlacz (zegar, spalanie, zasięg, przełączany przyciskiem na prawej manetce) zostaje i jest podłączony do BSI.
- Problem: bez RD4 nie da się ustawić godziny. Raise tego nie obsługuje, Diagbox też nie.

## Sprzęt

| Element | Model | Uwagi |
|---|---|---|
| MCU | NodeMCU-32S (ESP-32S, 38 pin) | logika 3,3 V, zasilanie 5 V na pin 5V |
| Transceiver CAN | KAmod CAN SN65HVD230 | 3,3 V, terminator 120 Ω **wyłączony** (szyna w aucie ma już terminację) |
| Przetwornica | LM2596 z wyświetlaczem | ustawiona na 5,0 V na wyjściu |
| Bezpiecznik | płaski mini 2 A w oprawce na przewód | zaraz za punktem wpięcia w +ACC |

Zasilanie: **czerwony przewód ACC** w wiązce między dekoderem Raise a radiem.
Nie stałe +12 V (żółty), bo rozładuje akumulator. Nie luźny przewód z radia, bo to sygnał biegu wstecznego.
ACC z Raise może trzymać do ok. 30 min po wyłączeniu silnika i to jest normalne.

## Okablowanie

| Z | Do |
|---|---|
| ACC 12 V → bezpiecznik 2 A | LM2596 IN+ |
| LM2596 OUT+ (5,0 V) | NodeMCU pin **5V** (prawy rząd, ostatni pin) |
| GND auta / LM2596 OUT− | NodeMCU GND, moduł CAN GND |
| NodeMCU **3V3** | moduł CAN VCC |
| NodeMCU **GPIO15** | moduł CAN TX |
| NodeMCU **GPIO18** | moduł CAN RX |
| moduł CAN CANH / CANL | para CAN przy wtyczce radia, równolegle do dekodera Raise |

Jeśli w aucie nic nie działa, w pierwszej kolejności zamień TX i RX.
Nie podłączać niczego do pinów SD0–SD3, CMD, CLK (flash).
Przy wgrywaniu przez USB odłącz 5 V z przetwornicy.

## Zmiany względem upstream

- `platformio.ini`:
  - płytka `nodemcu-32s`;
  - platforma przypięta do `espressif32@6.9.0` (Arduino-ESP32 core 2.0.x / ESP-IDF 4.4);
  - usunięty `upload_port = COM3` (Windows);
  - `monitor_speed` ustawiony na 115200 (zgodnie z `SERIAL_BAUD`);
  - biblioteki zmienione na utrzymywane forki: `esp32async/AsyncTCP`, `esp32async/ESPAsyncWebServer` ^3.12.1, ArduinoJson 6.
- `CanMessageSenderEsp32Idf.cpp`: sterownik `driver/can.h` zastąpiony przez `driver/twai.h` (`twai_*`, `TWAI_GENERAL_CONFIG_DEFAULT`). Dodane komunikaty błędów na Serial.
- `CaptiveRequestHandler.h`: `canHandle(...) const override`. W ESPAsyncWebServer 3.x metoda jest `const`. Bez tego override jest po cichu ignorowany i captive portal nie działa.
- `Config.h`: komentarz z płytką i okablowaniem. Piny bez zmian (HW_VERSION 14: RX=18, TX=15).
- Usunięte pliki Visual Studio, pusty `.ino` i windowsowe `.vscode/*`. Końce linii zmienione na LF.

## Stan

**Projekt nie był jeszcze kompilowany.** Poprzednia sesja nie miała dostępu do rejestru PlatformIO.
Zmiany API sprawdzone ręcznie ze źródłami ESP32Async/ESPAsyncWebServer 3.12.1.

Pierwsze zadanie: `pio run` i naprawa ewentualnych błędów kompilacji, z zachowaniem powyższych założeń.

## Jak działa kod (`PSAWifiDisplayControlMain.cpp`)

- AP WiFi „PSA display AP” / hasło `99999999` (w `Config.h`), IP 192.168.1.1, DNS przekierowuje wszystko na `/index.html`.
- `POST /rest/button` `{"button": <id>}` wysyła 10× ramkę 0x3E5 z kodem przycisku. Kody są w `src/Can/Structs/CanMenuStructs.h`.
- `CANSendTask`: co 65 ms wysyła 0x3E5 z samymi zerami („przycisk puszczony”).
- `CANReadTask`: czyta 0x21F (manetka radia). Seek Up + Seek Down jednocześnie wysyła przycisk MODE.
- `TEST_MODE` wysyła ramki udające BSI (0x036, 0x0F6). **Tylko na biurku, nigdy w aucie.**

## Ryzyka do sprawdzenia w aucie

- **Konflikt z dekoderem Raise.** Raise też może nadawać 0x3E5 albo reagować na 0x21F.
  Ciągłe nadawanie zer co 65 ms może kolidować z jego ramkami.
  Do sprawdzenia: czy po wpięciu ESP32 nadal działają przyciski przy kierownicy i komunikaty na wyświetlaczu.
  Jeśli są problemy, rozważ nadawanie 0x3E5 tylko przez chwilę po naciśnięciu przycisku w portalu.
- Ktoś z Raise PSA-RZ-15 zgłaszał, że dekoder nadpisuje jednostki wyświetlacza (km/h ↔ mph).
- Nie nadawać na CAN żadnych innych ramek bez wcześniejszego podsłuchu (sniff) i analizy.
- `esp_task_wdt_init(timeout, true)` to API core 2.x. Przy przejściu na core 3.x trzeba zmienić na `esp_task_wdt_config_t`.

## Plan

1. Kompilacja i wgranie (`pio run -t upload`, `pio device monitor`).
2. Test na biurku: zasilanie z USB, telefon łączy się z AP i otwiera stronę z przyciskami.
3. Test w aucie na tymczasowych przewodach: ustawienie godziny i sprawdzenie, czy wszystko, co obsługuje Raise, dalej działa.
4. Obudowa z drukarki 3D (**PETG albo ASA**, nie PLA, bo w aucie bywa ponad 60 °C).
   Potrzebne wymiary: NodeMCU-32S, LM2596 z wyświetlaczem, KAmod 27×10,5 mm, oprawka bezpiecznika.
   Trzeba też ustalić miejsce montażu (za radiem lub w schowku).
5. Montaż na stałe: lutowanie i koszulki termokurczliwe zamiast jumperów.

## Pomysły na później (opcjonalne)

- Tryb sniff: logowanie ramek CAN na Serial, żeby zbadać konflikt z Raise.
- Zmiana nazwy sieci i hasła WiFi.
- Wyłączanie WiFi po X minutach od startu.
