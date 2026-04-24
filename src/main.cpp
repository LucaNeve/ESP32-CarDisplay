#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <RTClib.h>
#include <Preferences.h>

// Pin definitions
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define I2C_SDA       8
#define I2C_SCL       9
#define BUTTON_UP     11  // btn3 → esp:11
#define BUTTON_DOWN   10  // btn2 → esp:10
#define BUTTON_OK     12  // btn1 → esp:12
#define LED_PIN       38


#define Y_LISTA 16 // y da cui parte la lista
#define DEBOUNCE_MS 150
#define DISPLAY_REFRESH_MS 100
#define BLINK_MS 400
#define SLEEP_HOLD_MS 1500        //  millisecondi per entrare in sleep

// Varibili globali
uint8_t cursorIndex = 0; // Indice del menu selezionato
unsigned long lastButtonTime = 0;
unsigned long lastDisplayTime = 0;

uint8_t editField = 0;          // 0=giorno, 1=mese, 2=anno (o 0=km)
bool blinkVisible = true;       // controlla se il campo è visibile o nascosto
unsigned long lastBlinkTime = 0;

unsigned long okPressTime = 0;    // quando è stato premuto OK
bool okHeld = false;               // OK è tenuto premuto
bool okWasHeld = false;




// Display and RTC objects
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
RTC_DS3231 rtc;
Preferences prefs;



// Tipologia scadenza
typedef enum {
  TIPO_DATA,
  TIPO_KM
} TipoScadenza;

// Struttura per una voce di scadenza
typedef struct {
  const char* nome;
  TipoScadenza tipo;
  union {
    struct {
      uint16_t giorno;
      uint16_t mese;
      uint16_t anno;
    } data;
    uint32_t km;
  } valore;
} Scadenza;

// Data iniziale comune
#define DATA_INIT_GIORNO 1
#define DATA_INIT_MESE   7
#define DATA_INIT_ANNO   2026

Scadenza makeData(const char* nome, uint16_t g, uint16_t m, uint16_t a) {
  Scadenza s;
  s.nome = nome;
  s.tipo = TIPO_DATA;
  s.valore.data = {g, m, a};
  return s;
}

Scadenza makeKm(const char* nome, uint32_t km) {
  Scadenza s;
  s.nome = nome;
  s.tipo = TIPO_KM;
  s.valore.km = km;
  return s;
}

Scadenza scadenze[5] = {
  makeData("Assicur", DATA_INIT_GIORNO, DATA_INIT_MESE, DATA_INIT_ANNO),
  makeData("Revisio",      DATA_INIT_GIORNO, DATA_INIT_MESE, DATA_INIT_ANNO),
  makeData("Bollo",  DATA_INIT_GIORNO, DATA_INIT_MESE, DATA_INIT_ANNO),
  makeData("Tagl.Dt",  DATA_INIT_GIORNO, DATA_INIT_MESE, DATA_INIT_ANNO),
  makeKm  ("Tagl.Km",  10000)
};


const uint8_t NUM_SCADENZE = sizeof(scadenze) / sizeof(scadenze[0]);

// Simple enum for UI states
enum UIState {
  STATE_LIST,
  STATE_EDIT,
  STATE_SLEEP
};

UIState uiState = STATE_LIST;

void salvaScadenze() {
  prefs.begin("scadenze", false);
  prefs.putBytes("data", scadenze, sizeof(scadenze));
  prefs.end();
}

void caricaScadenze() {
  prefs.begin("scadenze", false);
  size_t len = prefs.getBytesLength("data");
  if (len == sizeof(scadenze)) {
    prefs.getBytes("data", scadenze, sizeof(scadenze));
  }
  prefs.end();
}

void goToSleep() {
  salvaScadenze();

  // Messaggio sul display
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(20, 20);
  display.print("Salvataggio...");
  display.display();
  delay(800);
  display.clearDisplay();
  display.display(); // display off

  display.ssd1306_command(SSD1306_DISPLAYOFF);

  // Configura wake-up sul pin OK (LOW = premuto)
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_OK, LOW);

  esp_deep_sleep_start();
}


void handleButtons() {
  // --- Gestione hold OK ---
  if (digitalRead(BUTTON_OK) == LOW) {
    if (!okHeld) {
      okHeld = true;
      okWasHeld = false;
      okPressTime = millis();
    } else if (!okWasHeld && millis() - okPressTime > SLEEP_HOLD_MS && uiState == STATE_LIST) {
      okWasHeld = true;
      goToSleep();
    }
  } else {
    // Rilascio OK → pressione breve solo se non era un hold
    if (okHeld && !okWasHeld && millis() - okPressTime > DEBOUNCE_MS) {
      if (uiState == STATE_LIST) {
        editField = 0;
        blinkVisible = true;
        uiState = STATE_EDIT;

      } else if (uiState == STATE_EDIT) {
        Scadenza& s = scadenze[cursorIndex];
        if (s.tipo == TIPO_DATA) {
          editField++;
          if (editField > 2) uiState = STATE_LIST;
        } else {
          uiState = STATE_LIST;
        }
      }
    }
    okHeld = false;
    okWasHeld = false;
  }

  // --- UP e DOWN con debounce ---
  if (millis() - lastButtonTime < DEBOUNCE_MS) return;

  if (uiState == STATE_LIST) {
    if (digitalRead(BUTTON_UP) == LOW) {
      lastButtonTime = millis();
      if (cursorIndex > 0) cursorIndex--;
      else cursorIndex = NUM_SCADENZE - 1;

    } else if (digitalRead(BUTTON_DOWN) == LOW) {
      lastButtonTime = millis();
      if (cursorIndex < NUM_SCADENZE - 1) cursorIndex++;
      else cursorIndex = 0;
    }

  } else if (uiState == STATE_EDIT) {
    Scadenza& s = scadenze[cursorIndex];

    if (s.tipo == TIPO_DATA) {
      if (digitalRead(BUTTON_UP) == LOW) {
        lastButtonTime = millis();
        if (editField == 0) { if (s.valore.data.giorno < 31) s.valore.data.giorno++; else s.valore.data.giorno = 1; }
        else if (editField == 1) { if (s.valore.data.mese < 12) s.valore.data.mese++; else s.valore.data.mese = 1; }
        else if (editField == 2) { if (s.valore.data.anno < 2099) s.valore.data.anno++; else s.valore.data.anno = 2000; }

      } else if (digitalRead(BUTTON_DOWN) == LOW) {
        lastButtonTime = millis();
        if (editField == 0) { if (s.valore.data.giorno > 1) s.valore.data.giorno--; else s.valore.data.giorno = 31; }
        else if (editField == 1) { if (s.valore.data.mese > 1) s.valore.data.mese--; else s.valore.data.mese = 12; }
        else if (editField == 2) { if (s.valore.data.anno > 2000) s.valore.data.anno--; else s.valore.data.anno = 2099; }

      }
    } else { // TIPO_KM
      if (digitalRead(BUTTON_UP) == LOW) {
        lastButtonTime = millis();
        s.valore.km += 1000;

      } else if (digitalRead(BUTTON_DOWN) == LOW) {
        lastButtonTime = millis();
        if (s.valore.km >= 1000) s.valore.km -= 1000;
      }
    }
  }
}

void setup() {
  pinMode(BUTTON_UP, INPUT_PULLUP);
  pinMode(BUTTON_DOWN, INPUT_PULLUP);
  pinMode(BUTTON_OK, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  Serial.begin(115200);

  Wire.begin(I2C_SDA, I2C_SCL);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.display();

  caricaScadenze();

  if (!rtc.begin()) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("RTC ERROR");
    Serial.print("Errore nell'inizializzazione del modulo RTC");
    display.display();
    while (1);
  }

  if (rtc.lostPower()) {
  rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
}

void loop() {
  handleButtons();
  switch (uiState) {
    case STATE_LIST:

      if (millis() - lastDisplayTime < DISPLAY_REFRESH_MS) break;
      lastDisplayTime = millis();

      display.clearDisplay();
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);

      display.setCursor(0, 0);
      display.printf("OGGI: %02d/%02d/%04d", rtc.now().day(), rtc.now().month(), rtc.now().year());

      for (uint8_t i = 0; i < NUM_SCADENZE; i++) {
        uint8_t y = Y_LISTA + (i * 8);
        
        char warning = ' ';
        bool scaduta = false;
        int giorni = 0;

        if (scadenze[i].tipo == TIPO_DATA) {
          DateTime scadenza(
            scadenze[i].valore.data.anno,
            scadenze[i].valore.data.mese,
            scadenze[i].valore.data.giorno,
            0, 0, 0
          );

          TimeSpan diff = scadenza - rtc.now();
          giorni = diff.days();
          scaduta = (giorni < 0);

          if (scaduta) {
            display.fillRect(0, y, 128, 8, SSD1306_WHITE);
            display.setTextColor(SSD1306_BLACK);
          } else {
            display.setTextColor(SSD1306_WHITE);
            if (giorni < 31) warning = '!';
          }
        } else {
          display.setTextColor(SSD1306_WHITE);
        }

        display.setCursor(0, y);
        display.printf(i == cursorIndex ? "> %s" : "%s", scadenze[i].nome);
        display.setCursor(58, y);
        // display.print(":");

        // display.setCursor(68, y);
        if (scadenze[i].tipo == TIPO_DATA) {
          if (scaduta) {
            display.print("SCADUTA");
          } else {
            display.printf("%02d/%02d/%04d%c",
              scadenze[i].valore.data.giorno,
              scadenze[i].valore.data.mese,
              scadenze[i].valore.data.anno,
              warning
            );
          }

        } else {
          display.printf("%lu km", scadenze[i].valore.km);
        }
      }

      // Testo fisso ultima riga
      display.setCursor(0, 56);
      display.print("Tieni OK per salvare");

      if(okHeld){
        uint8_t progress = map(millis() - okPressTime, 0, SLEEP_HOLD_MS, 0, 128);
        progress = min(progress, (uint8_t)128);
        display.fillRect(0, 56, progress, 8, SSD1306_WHITE);
      }
      display.display();
      break;

    case STATE_EDIT: {
      Scadenza& s = scadenze[cursorIndex];

      if(s.tipo == TIPO_DATA){
        if (millis() - lastBlinkTime > BLINK_MS) {
          lastBlinkTime = millis();
          blinkVisible = !blinkVisible;
        }
      } else {
        blinkVisible = true; // per i km non serve il blink, sempre visibili
      }

      display.clearDisplay();
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);

      // Intestazione
      display.setCursor(0, 0);
      display.printf("MODIFICA: %s", scadenze[cursorIndex].nome);
      display.drawLine(0, 10, 128, 10, SSD1306_WHITE);

      
      display.setTextSize(2);
      display.setCursor(4, 18);

      if (s.tipo == TIPO_DATA) {
        // Giorno — lampeggia se editField == 0
        if (editField == 0 && !blinkVisible) display.print("  ");
        else display.printf("%02d", s.valore.data.giorno);

        display.print("/");

        // Mese — lampeggia se editField == 1
        if (editField == 1 && !blinkVisible) display.print("  ");
        else display.printf("%02d", s.valore.data.mese);

        display.print("/");

        // Anno — lampeggia se editField == 2
        if (editField == 2 && !blinkVisible) display.print("    ");
        else display.printf("%04d", s.valore.data.anno);

      } else { // TIPO_KM
        if (!blinkVisible) display.print("      ");
        else display.printf("%lu", s.valore.km);

        display.setTextSize(1);
        display.setCursor(4, 44);
        display.print("+/- 1000 km");
      }

      // Istruzione in basso
      display.setTextSize(1);
      display.setCursor(0, 56);
      if (s.tipo == TIPO_DATA) {
        if (editField == 0)      display.print("OK: conferma giorno");
        else if (editField == 1) display.print("OK: conferma mese");
        else                     display.print("OK: salva ed esci");
      } else {
        display.print("OK: salva ed esci");
      }
      
      display.display();
      break;
    }

    case STATE_SLEEP:
      break;
  }
}

