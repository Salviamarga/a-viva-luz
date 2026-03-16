//*----- A VIVA LUZ -----*//
// Por María José Dávila Rivera
// Materia Sentiens - Fundamentos 3: Diseño y tecnología
// Última actualización: domingo 15 de marzo, 2026


// AVISO: Este código fue construido con ayuda de distintos repositorios web, Gemini 3, y revisiones por parte de Juan Manuel Dávila Rivera.

//*----- REPOSITORIOS WEB -----*//

/* Generalidades Arduino
https://docs.arduino.cc/language-reference/en/structure/sketch/setup/
https://docs.arduino.cc/language-reference/en/functions/math/map/
https://docs.arduino.cc/language-reference/en/functions/math/constrain/
*/

/* LED
https://docs.arduino.cc/built-in-examples/digital/BlinkWithoutDelay/
 */

/* Sensor DHT22
https://www.instructables.com/How-to-use-DHT-22-sensor-Arduino-Tutorial/
*/

/* Sensor VL53L0x
https://www.tastethecode.com/testing-out-different-sensor-for-pellet-level-monitoring
https://learn.adafruit.com/adafruit-vl53l0x-micro-lidar-distance-sensor-breakout/pinouts
https://www.luisllamas.es/arduino-sensor-distancia-vl53l0x/
*/

/* Liquid Crystal Display (LCD)
https://docs.arduino.cc/learn/electronics/lcd-displays/
https://docs.arduino.cc/libraries/liquidcrystal/
https://naylampmechatronics.com/blog/35_tutorial-lcd-con-i2c-controla-un-lcd-con-solo-dos-pines.html
*/



/*----- VARIABLES -----*/

// IMPORTACIÓN DE MÓDULOS
#include <Wire.h> // Acceso a módulos I2C como la pantalla
#include <LiquidCrystal_I2C.h> // Manipulación de la pantalla LCD
#include "DHT.h" // Librería del sensor de temperatura y humedad
#include "Adafruit_VL53L0X.h" // Librería del sensor de proximidad

// DECLARACIÓN DE PINES
#define DHTPIN 2
#define DHTTYPE DHT22
#define PIN_LED 9

// DECLARACIÓN DE INSTANCIAS / SENSORES
DHT dht(DHTPIN, DHTTYPE); // Sensor DHT22
LiquidCrystal_I2C lcd(0x27, 16, 2); // Asigna la memoria para el LCD
Adafruit_VL53L0X lox = Adafruit_VL53L0X(); // Sensor VL53L0X

VL53L0X_RangingMeasurementData_t measure1;

//*----- VARIABLES DE ESTADO -----*//

// LONG: entero con más memoria. Entre menos y más mil millones.
long originalLifetime = 18000;
long remainingLifetime = 18000;
unsigned long lastCheck = 0; // Lo mismo pero usa la memoria del signo (solo positivo)
// De cero a cinco mil millones
float breathingPhase = 0; // Número decimal para el efecto de respiración del LED
int checkFrequency = 1000; // Frecuencia de revisión en milisegundos

bool showStats = false; // Controla si mostramos temperatura/humedad o el contador
unsigned long lastDisplayChange = 0; 
const int displayInterval = 4000; // Tiempo que se queda cada pantalla (4 seg)

// Carácter personalizado para la barra de vida (un bloque sólido) en el display LCD
byte bloque[8] = { B11111, B11111, B11111, B11111, B11111, B11111, B11111, B11111 };

void setup(){
  Serial.begin(9600);
  dht.begin();
  lcd.init();
  lcd.backlight();
  lcd.createChar(0, bloque); // Crea el cuadrito de la barra

  pinMode(PIN_LED, OUTPUT);

  // Si el sensor de proximidad falla, muestra error
  if(!lox.begin(0X30)){
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("ERROR :(");
    Serial.println("Error sensor proximidad");
    while(1);
  }
  lox.startRangeContinuous();
}


void loop(){
  unsigned long currentTime = millis();

  // Lógica principal de sensores y degradación (se ejecuta cada 1 segundo)
  if(currentTime - lastCheck >= checkFrequency){
    lastCheck = currentTime;
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    long distance = readProximity();

    float degradation = 1.0;

    // Aumenta la degradación según las condiciones ambientales
    if(h > 55){
      degradation += (h - 55) * 0.2;
    }
    if(t > 24){
      degradation += (t - 24) * 0.5;
    }
    // Si alguien se acerca, la pieza sufre más
    if(distance < 1500){
      degradation += 5.0 * (1 - (distance / 1500));
    }

    remainingLifetime -= (long) degradation;

    if(remainingLifetime < 0){
      remainingLifetime = 0;
    }

    // Cambia entre mostrar el contador o las estadísticas de T/H
    if(currentTime - lastDisplayChange >= displayInterval){
      showStats = !showStats;
      lastDisplayChange = currentTime;
    }

    updateScreen(degradation, t, h, distance);
  }

  updateLight(); // Mantiene el efecto de la luz siempre fluyendo
}

void updateLight(){
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  long d = readProximity();

  float maxLight;

  // Si hay alguien cerca la luz se apaga, si está lejos brilla según la distancia
  if(d >= 1500){
    maxLight = ((float)d / 5000.0);
  }
  else if(d < 750){
    maxLight = 0.0;
  }

  // Si la pieza muere, queda una luz mínima de advertencia
  // No hay interacción con el usuario!!
  if(remainingLifetime <= 0){
    maxLight = 0.1;
  }

  // El ritmo de la respiración cambia según la humedad
  double modBreathing = 1.0;
  if(h < 60){
    breathingPhase += 0.1;
    modBreathing = (0.5 + 0.5 * sin(breathingPhase)) * maxLight;
  }
  else if(60 <= h && h < 75){
    breathingPhase += 0.1 / 3;
    modBreathing = (0.5 + 0.5 * sin(breathingPhase)) * maxLight;
  }
  else if(h <= 100){
    breathingPhase += 0.1 / 6;
    modBreathing = (0.5 + 0.5 * sin(breathingPhase)) * maxLight;
  }

  analogWrite(PIN_LED, (int)(modBreathing * 255));
}

long readProximity(){
  lox.rangingTest(&measure1, false);
  if(measure1.RangeStatus != 4) { // Si el sensor lee algo dentro del rango
    return (measure1.RangeMilliMeter);
  } 
  return 5000; // Valor por defecto si no detecta nada
}

void shutDown(){
  analogWrite(PIN_LED, 0); // Apaga todo
}

void updateScreen(float f, float t, float h, long distance){
  lcd.clear(); 
  
  // Si alguien está muy cerca, ignora todo y pide distancia
  if(distance < 750){
    lcd.setCursor(4, 0);
    lcd.print("CUIDADO");
    lcd.setCursor(4, 1);
    lcd.print("ALEJESE!");
    return; 
  }

  // Display 1: Mostrar temperatura y humedad
  if(showStats){
    lcd.setCursor(0, 0);
    lcd.print("Temp: "); lcd.print(t, 1); lcd.print("C");
    lcd.setCursor(0, 1);
    lcd.print("Hum:  "); lcd.print(h, 1); lcd.print("%");
  } 
  // Display 2: Mostrar el contador de vida y la barra visual
  else {
    lcd.setCursor(0, 0);
    int h_rest = remainingLifetime / 3600; // Horas
    int m_rest = (remainingLifetime % 3600) / 60; // Minutos
    int s_rest = remainingLifetime % 60; // Segundos

    if (h_rest < 10) lcd.print("0"); lcd.print(h_rest); lcd.print(":");
    if (m_rest < 10) lcd.print("0"); lcd.print(m_rest); lcd.print(":");
    if (s_rest < 10) lcd.print("0"); lcd.print(s_rest);
    
    lcd.setCursor(10, 0);
    lcd.print("x"); lcd.print(f, 1); // Muestra la velocidad de degradación actual

    lcd.setCursor(0, 1);
    if (remainingLifetime <= 0) {
      lcd.print("PIEZA DAÑADA"); //Texto que se muestra cuando el contador de vida llega a su fin
    } else {
      // Dibuja la barra de vida mapeando el tiempo restante a los 16 espacios del LCD
      int numB = map(remainingLifetime, 0, originalLifetime, 0, 16);
      for (int i = 0; i < numB; i++) lcd.write(0);
    }
  }
}