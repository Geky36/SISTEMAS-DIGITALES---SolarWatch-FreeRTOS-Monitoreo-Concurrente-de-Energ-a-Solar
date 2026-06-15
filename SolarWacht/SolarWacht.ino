#include <Arduino_FreeRTOS.h>
#include <queue.h> 
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ── Pines del Circuito ──────────────────────────────────────
const int pinPanel   = A0; 
const int pinBateria = A1; 
const int ledVerde   = 8; 
const int ledRojo    = 9;  

LiquidCrystal_I2C lcd(0x27, 16, 2); 

struct DatosSistema {
  float vPanel;
  float vBateria;
};

QueueHandle_t xColaDatos;

// Prototipos
void vTareaLectura(void *pvParameters);
void vTareaGobernanzaLCD(void *pvParameters);

void setup() {
  Serial.begin(9600);
  pinMode(ledVerde, OUTPUT);
  pinMode(ledRojo, OUTPUT);

  lcd.init();
  lcd.backlight();
  
  xColaDatos = xQueueCreate(1, sizeof(DatosSistema));

  if (xColaDatos != NULL) {
    xTaskCreate(vTareaLectura, "Lectura", 128, NULL, 2, NULL);
    xTaskCreate(vTareaGobernanzaLCD, "ControlLCD", 150, NULL, 1, NULL);
  }
}

void loop() {} // FreeRTOS gobierna

// ── TAREA 1: LECTURA DE SENSORES (Promediado anti-ruido) ─────
void vTareaLectura(void *pvParameters) {
  DatosSistema datosEnviados; 

  for (;;) {
    // Tomamos 10 muestras y las promediamos para eliminar el ruido de los LEDs
    long sumPanel = 0;
    long sumBat = 0;
    
    for(int i = 0; i < 10; i++) {
      sumPanel += analogRead(pinPanel);
      sumBat += analogRead(pinBateria);
      vTaskDelay(pdMS_TO_TICKS(2)); // Pequeña pausa entre muestras
    }
    
    int avgPanel = sumPanel / 10;
    int avgBat = sumBat / 10;

    // Mapeo limpio
    datosEnviados.vPanel = map(avgPanel, 0, 1023, 0, 700) / 100.0;
    // Ajuste: si tu mínimo real es 4V, mapeamos desde ahí
    datosEnviados.vBateria = map(avgBat, 820, 1023, 350, 450) / 100.0;

    xQueueSend(xColaDatos, &datosEnviados, portMAX_DELAY);
    vTaskDelay(pdMS_TO_TICKS(500)); 
  }
}

// ── TAREA 2: GOBERNANZA Y LCD ──────────────────────────────
void vTareaGobernanzaLCD(void *pvParameters) {
  DatosSistema datosRecibidos;

  for (;;) {
    if (xQueueReceive(xColaDatos, &datosRecibidos, portMAX_DELAY) == pdTRUE) {
      const char* estadoTxt = ""; 

      // Lógica actualizada:
      // Si < 3.60V: Critico (Rojo encendido, Verde apagado)
      // Si 3.60V a 4.20V: Optima (Ambos encendidos)
      // Si > 4.20V: Llena (Verde encendido, Rojo apagado)
      
      if (datosRecibidos.vBateria < 3.60) {
        digitalWrite(ledVerde, LOW);
        digitalWrite(ledRojo, HIGH);
        estadoTxt = "CRITICA";
      } 
      else if (datosRecibidos.vBateria >= 4.20) {
        digitalWrite(ledVerde, HIGH);
        digitalWrite(ledRojo, LOW);
        estadoTxt = "LLENA  ";
      } 
      else {
        digitalWrite(ledVerde, HIGH);
        digitalWrite(ledRojo, HIGH);
        estadoTxt = "OPTIMA ";
      }

      // Impresión en LCD
      lcd.setCursor(0, 0);
      lcd.print("Pan:"); lcd.print(datosRecibidos.vPanel, 2); lcd.print("V      ");
      lcd.setCursor(0, 1);
      lcd.print("Bat:"); lcd.print(datosRecibidos.vBateria, 2); lcd.print("V ");
      lcd.print(estadoTxt); 
    }
  }
}