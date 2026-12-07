/*
  ============================================================
  MONITOR DE CLORO  (Version Fisica v1.0)
  ============================================================
  Conexiones comunes (placa real y Wokwi):
    Modulo SD (SPI) ........................... CS D10, MOSI D11, MISO D12, SCK D13
    Joystick .................................. VERT A1, HORZ A0, SEL D2
    LED RGB catodo comun ...................... R D3, G D5, B D6 (resistencia en c/u)
                                                El modulo real trae los pines en orden
                                                B G R -   ->  '-' va a GND
    Buzzer .................................... D4

  [HW] Placa real (HW_REAL 1): LCD 1602 PARALELO + RTC DS1302
    LCD 1602 paralelo, modo 4 bits (numero = pin del LCD, de 1 a 16):
       1 VSS -> GND          5 RW -> GND           11 D4 -> D7 *    15 A -> 5V (220 ohm)
       2 VDD -> 5V           6 E  -> A3            12 D5 -> D8 *    16 K -> GND
       3 V0  -> cursor de un potenciometro 10k     13 D6 -> A4
                (sus extremos a 5V y GND)          14 D7 -> A5
       4 RS  -> A2           7 a 10 (D0-D3) sin conectar
    RTC DS1302 (3 hilos, NO es I2C) ........... CLK D7 *, DAT D8 *, RST D9, VCC 5V, GND
      * D7 y D8 los COMPARTEN el LCD y el DS1302: dos cables al mismo pin
        (usa la protoboard). Explicacion en CAMBIOS v3.3.
    Pines libres: ninguno (D0/D1 son del USB). LoRa ya no cabe; ver CAMBIOS v3.3.
    Librerias (IDE): RTClib de Adafruit (acepta instalar tambien Adafruit BusIO).
      SD y LiquidCrystal vienen con el IDE. LiquidCrystal I2C solo con LCD_I2C 1.

  Simulacion Wokwi (HW_REAL 0): igual al diagrama
    LCD 1602 I2C (0x27) + RTC DS1307 (0x68) ... A4 (SDA) / A5 (SCL)
    Reservado para LoRa (futuro) .............. D7, D8 (CS), D9 + bus SPI

  Funcionamiento main
    - Modo producción, donde las lecturas son cada 60seg y modo prueba, para
      simulaciones en Wokwi donde las lecturas son cada 2seg.
      El modo prueba tiene un rango de 70% lecturas "normales", 15% < 3.0ppm
      y 15% > 5.0ppm, con tal de probar alertas y confirmaciones.
      ([FIX] v2: el comentario decia "15% > 3.0" y "15% < 5.0", estaba al reves)
    - Cada lectura se guarda en la SD con registros de largo fijo (25 bytes),
      asi se pueden leer las ultimas 720 lecturas sin gastar RAM, las lecturas
      deberian tener fecha y hora gracias al bendito modulo RTC que venia en
      la caja, asi que hay que instalarlo SI O SI, o las fechas van a quedar
      ambiguas en el log.
    - Para producción, alerta si ppm < 3.0 o ppm > 5.0.
    - Todos los valores de ppm se manejan como entero x10 (4.2 ppm = 42).

  ============================================================
  CAMBIOS v2   (busca las etiquetas en el codigo)
    [FIX] = correccion de un error   [QOL] = mejora de uso   [OPT] = optimizacion
  ------------------------------------------------------------
  [FIX] Boton: el rebote al SOLTAR podia generar un segundo clic (Wokwi simula
        rebote en SEL por defecto). Ahora hay antirrebote real.
  [FIX] SD: el reintento nunca podia reconectar (SD.begin() falla siempre la 2a
        vez si no se llama SD.end() antes) y, sin tarjeta, bloqueaba la interfaz
        hasta ~2 s en CADA lectura. Ahora reintenta cada 30 s en segundo plano,
        o al instante cuando pides un dump o el promedio.
  [FIX] Sin RTC todas las lecturas quedaban con 2000-01-01 00:00:00. Ahora usa
        2000-01-01 + tiempo desde el encendido, asi el log al menos queda ordenado.
  [QOL] Joystick horizontal (A0): izquierda = volver, derecha = entrar / pagina.
  [QOL] Mantener arriba/abajo: primer paso inmediato, despues repite mas rapido.
  [QOL] Al confirmar una alerta vuelves a la pantalla donde estabas (antes
        siempre al menu; molestaba si estabas mirando la lectura en vivo).
  [QOL] 60 s sin tocar nada -> vuelve sola a "Lectura en vivo".
  [QOL] 5 min sin tocar nada -> apaga la luz del LCD. El primer toque solo la
        enciende (no ejecuta nada). Una alerta siempre la enciende.
  [QOL] Recordatorio: si una alerta confirmada sigue activa 30 min, vuelve a sonar.
  [QOL] "Promedio": 3a pagina con el periodo que cubren los datos (inicio/fin),
        numero de pagina y flechas arriba/abajo como pista de navegacion.
  [QOL] El menu dice "24m" en vez de "12h" en modo prueba (720 lecturas x 2 s).
  [QOL] Nuevo item "Sonido" para silenciar el buzzer. NO se guarda y vuelve a ON
        al pasar a Produccion, para que nunca quede mudo en uso real por olvido.
  [QOL] "Lectura en vivo" marca '?' si falta el RTC (antes solo '!' para la SD).
  [QOL] Comandos por monitor serial (util en Wokwi, donde no puedes sacar la SD):
          d = volcar las ultimas 720 lecturas    s = estado y estadisticas
          t AAAA-MM-DD HH:MM:SS = ajustar reloj  ? = ayuda
  [QOL] Un dump sin lecturas validas ya no deja un archivo vacio en la SD.
  [OPT] La lectura de las ultimas 720 lecturas estaba duplicada (analizar y
        crearDump). Ahora comparten abrirUltimas() / copiarUltimas(); esta ultima
        tambien sirve para el volcado por serial.
  [OPT] imprimirPpm() sirve para LCD y Serial (antes el serial lo armaba a mano).
  [OPT] snprintf reemplazado por ponerNum(): ~1.5 KB menos de flash.
  [OPT] La alerta se evalua ANTES de escribir en la SD: reacciona aunque la SD tarde.

  ============================================================
  CAMBIOS v3   (etiqueta [V3] en el codigo)
  ------------------------------------------------------------
  [V3] Cierre de alerta con 2 lecturas: una alerta (BAJO o ALTO) se abre con UNA
       lectura fuera de rango, pero solo termina tras LECTURAS_CIERRE lecturas
       normales SEGUIDAS. Evita que un valor rondando 3.0 ppm haga sonar el buzzer
       una y otra vez. Pasar de BAJO a ALTO (o al reves) sigue siendo inmediato.
  [V3] Ajustar reloj desde el menu (alternativa al comando serial 't'):
       arriba/abajo cambia el valor, boton o derecha pasa al siguiente campo,
       izquierda vuelve al anterior (en el primero cancela). Boton o derecha en el
       ultimo campo (minutos) guarda con segundos = 0. Requiere RTC conectado.
  [V3] Alertas ignoradas: una alerta que termina sin que NADIE la haya confirmado
       suma 1 al contador "Ignoradas" (menu) y guarda la fecha/hora de su inicio.
         - El contador de Produccion vive en EEPROM (sobrevive a cortes de luz).
         - El de modo prueba es aparte y solo en RAM (no gasta la EEPROM ni
           ensucia el contador real).
         - Todas las alertas, confirmadas o ignoradas, quedan en ALERTAS.CSV
           (ALPRUEBA.CSV en modo prueba): inicio, fin, tipo, peor valor, estado.
         - En la pantalla "Ignoradas", derecha -> "Borrar contador?" (no borra el CSV).
       Comando serial nuevo: a = mostrar el registro de alertas.
  [V3] Al cambiar de modo con una alerta activa, esa alerta se cierra y registra
       en el modo en que empezo (antes pasaba al otro modo).
  [V3] Menu reordenado: "Ignoradas" queda segundo, justo bajo "Lectura en vivo".
       Los items ahora tienen nombre (IT_...) en vez de numeros sueltos.
  [FIX] LED RGB: despues del verde de "confirmada" volvia a ROJO mientras la alerta
       seguia abierta (cloro aun fuera de rango o esperando LECTURAS_CIERRE lecturas
       normales; ~2 min en Produccion). Ahora solo una alerta SIN confirmar pone el
       LED rojo (amarillo parpadeante en daltonismo); confirmada -> verde 5 s -> azul.
       Tambien: una alerta nueva durante esos 5 s de verde ya no queda tapada por el verde.
  [OPT] ponerFecha() arma "AAAA-MM-DD HH:MM:SS" para el log y el registro de alertas.

  ============================================================
  CAMBIOS PARA VERSION FISICA v1.0  (etiqueta [HW]: de Wokwi a los componentes reales)
  ------------------------------------------------------------
  Wokwi vs. componentes reales:
    LCD ....... Wokwi: 1602 con adaptador I2C  | Real: 1602 PARALELO (16 pines, sin adaptador)
    RTC ....... Wokwi: DS1307 (I2C)            | Real: DS1302 (3 hilos: CLK, DAT, RST)
                (y v3 compilaba para un DS3231: eran tres relojes distintos)
    LED RGB ... igual (catodo comun). Solo cambia el orden de pines: B G R -
    SD, joystick y buzzer: sin foto, se asumen como en Wokwi (ver BUZZER_PASIVO).
    HC-SR04 y sensor de sonido: este sketch no los usa.

  [HW] HW_REAL elige el hardware: 1 = placa real, 0 = Wokwi (el diagrama actual
       funciona sin tocarlo). Debajo, LCD_I2C y RTC_MODELO se pueden cambiar a mano
       si despues compras un adaptador I2C para el LCD o un DS3231.
  [HW] LCD paralelo con la libreria LiquidCrystal (viene con el IDE), modo 4 bits.
       Sin potenciometro de contraste en V0 la pantalla se ve vacia o con cuadros
       negros aunque el programa funcione bien: girarlo es lo primero a revisar.
  [HW] Luz del LCD: sin adaptador I2C no queda pin para apagarla, asi que queda
       siempre encendida y LUZ_MS no hace nada. El resto del reposo sigue igual.
  [HW] DS1302: RTClib no lo soporta. Se agrego un driver minimo (clase Reloj_DS1302)
       con los mismos metodos que ya usaba el sketch: begin(), now(), adjust() y
       lostPower(). De RTClib se sigue usando DateTime y TimeSpan.
         - begin() escribe y relee un byte de la RAM del chip para saber si esta
           conectado (el DS1302 no responde como uno I2C). Asi rtcOk, el '?' de
           "Lectura en vivo" y "RTC: ERROR" al arrancar siguen siendo reales.
         - Apaga el cargador lento (trickle) del chip: la CR2032 NO es recargable.
         - lostPower() = oscilador detenido (bit CH) o fecha invalida -> al arrancar
           se pone la hora de compilacion, igual que antes.
         - Lee bien la hora aunque otro programa lo haya dejado en modo 12 h.
         - Es menos preciso que un DS3231 (puede correrse del orden de 1 min al mes):
           corrige con "Ajustar reloj" o con el comando serial 't'.
  [HW] Pines: LCD paralelo (6) + DS1302 (3) = 9, y solo quedaban 7 libres.
       CLK y DAT del DS1302 comparten D7 y D8 con las lineas D4 y D5 del LCD.
       Es seguro: el DS1302 ignora CLK/DAT mientras RST esta en LOW, y el LCD ignora
       sus lineas mientras E esta en LOW. El driver deja DAT como SALIDA al terminar,
       porque LiquidCrystal configura sus pines una sola vez (en begin()).
       CONSECUENCIA: D7-D9 dejan de estar reservados para LoRa y no queda ningun pin
       analogico libre para el sensor de cloro real. Para recuperarlos:
         - Adaptador I2C (PCF8574) en el LCD -> LCD_I2C 1: libera A2 y A3 (sirven
           para el sensor). El DS1302 se queda en D7, D8, D9 sin compartir.
         - Ademas un DS3231 -> RTC_MODELO 3231: libera tambien D7, D8, D9 (LCD y reloj
           en A4/A5, como en Wokwi). Es la unica combinacion con pines para LoRa.
  [HW] randomSeed: A3 ya no esta libre (es la E del LCD). La semilla ahora sale de
       la hora del RTC, micros() y el ruido del joystick.
  [HW] BUZZER_PASIVO: Wokwi usa un buzzer pasivo (tone). Si el tuyo es activo
       (suena con solo darle 5V), pon 0 y se maneja con digitalWrite.
  [FIX] El comentario "si tienes DS1307: RTC_DS1307 rtc;" no compilaba: RTC_DS1307
       no tiene lostPower(). Ahora relojSinHora() usa isrunning() en ese caso.
*/

// ---------------- [HW] Hardware ----------------
// 1 = componentes reales: LCD 1602 PARALELO + RTC DS1302
// 0 = simulacion en Wokwi (diagrama actual): LCD 1602 I2C + RTC DS1307
#define HW_REAL 1

#if HW_REAL
  #define LCD_I2C     0     // poner 1 si hay adaptador I2C (PCF8574) al LCD
  #define RTC_MODELO  1302  // 1302, 1307 o 3231
#else
  #define LCD_I2C     1
  #define RTC_MODELO  1307  // el diagrama de Wokwi tiene un DS1307
#endif

#define BUZZER_PASIVO 1     // [HW] 1 = pasivo (tone, como en Wokwi). 0 = activo (suena con 5V)

#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <EEPROM.h>
#include <RTClib.h>               // con el DS1302 solo se usa DateTime / TimeSpan
#if LCD_I2C
  #include <LiquidCrystal_I2C.h>
#else
  #include <LiquidCrystal.h>      // [HW] LCD paralelo (libreria incluida en el IDE)
#endif

// ---------------- Configuracion ----------------
#define DEBUG_SERIAL    1     // 1 = imprime eventos por el monitor serial
#define COMANDOS_SERIAL 1     // [QOL] 1 = acepta comandos por el monitor serial (d, s, t, ?)
#define JOY_INVERTIR_Y  0     // poner 1 si arriba/abajo queda al reves
#define JOY_USAR_X      1     // [QOL] 1 = usa HORZ (A0). Poner 0 si A0 no esta conectado (leeria ruido)
#define JOY_INVERTIR_X  0     // [QOL] poner 1 si izquierda/derecha queda al reves
#define USAR_SERIAL     (DEBUG_SERIAL || COMANDOS_SERIAL)

const long BAUDIOS = 9600;                // con 115200 el comando 'd' tarda ~2 s en vez de ~20 s

const int  UMBRAL_BAJO_X10 = 30;          // 3.0 ppm
const int  UMBRAL_ALTO_X10 = 50;          // 5.0 ppm
const unsigned long INTERVALO_PROD_MS   = 60000UL;
const unsigned long INTERVALO_PRUEBA_MS = 2000UL;
const unsigned long VERDE_MS = 5000UL;    // duracion del verde al confirmar
const unsigned long MSG_MS   = 2500UL;    // duracion de mensajes en pantalla
const uint16_t N_DUMP = 720;              // 12 h a 1 lectura por minuto

// [QOL] Tiempos de interfaz. 0 en cualquiera para desactivar esa funcion.
const unsigned long REPOSO_MS      = 60000UL;    // inactividad -> "Lectura en vivo"
const unsigned long LUZ_MS         = 300000UL;   // inactividad -> apaga la luz del LCD (5 min, solo LCD I2C)
const unsigned long RECORDAR_MS    = 1800000UL;  // alerta confirmada que sigue activa -> vuelve a sonar (30 min)
const unsigned long REPETIR_INI_MS = 400UL;      // mantener joystick: espera antes de empezar a repetir
const unsigned long REPETIR_MS     = 150UL;      // mantener joystick: velocidad de repeticion
const unsigned long REBOTE_MS      = 30UL;       // [FIX] antirrebote del boton
const unsigned long REINTENTO_SD_MS = 30000UL;   // [FIX] reintento de la SD en segundo plano

// [V3] Lecturas normales SEGUIDAS para dar por terminada una alerta (1 = como en v2)
const byte LECTURAS_CIERRE = 2;

// [V3] Mapa de la EEPROM
//   0     daltonismo (v2)
//   1     marca de formato: si no es EE_MARCA, el contador se inicia en 0
//   2..7  contador de alertas ignoradas de Produccion (struct Ignoradas)
const int  EE_DALTONISMO = 0, EE_MARCA_DIR = 1, EE_IGNORADAS = 2;
const byte EE_MARCA = 0xA5;

// ---------------- Pines ----------------
const byte PIN_SD_CS  = 10;
const byte PIN_JOY_Y  = A1;
const byte PIN_JOY_X  = A0;               // [QOL] antes quedaba libre
const byte PIN_JOY_SW = 2;
const byte PIN_RGB_R  = 3;                // OJO: D3 comparte Timer2 con tone(); usar solo digitalWrite aqui
const byte PIN_RGB_G  = 5;
const byte PIN_RGB_B  = 6;
const byte PIN_BUZZER = 4;

#if !LCD_I2C
// [HW] LCD paralelo, modo 4 bits (RW a GND). D7 y D8 se comparten con el DS1302.
const byte PIN_LCD_RS = A2;
const byte PIN_LCD_E  = A3;
const byte PIN_LCD_D4 = 7;                // + CLK del DS1302
const byte PIN_LCD_D5 = 8;                // + DAT del DS1302
const byte PIN_LCD_D6 = A4;
const byte PIN_LCD_D7 = A5;
#endif

#if RTC_MODELO == 1302
// [HW] DS1302. Con LCD_I2C 1 se pueden dejar igual (ya no se comparten), pero
// nunca en A4/A5, que pasan a ser SDA/SCL.
const byte PIN_DS_CLK = 7;
const byte PIN_DS_DAT = 8;
const byte PIN_DS_RST = 9;                // RST = CE: este pin NO se puede compartir
#endif

// ---------------- Formato del registro (25 bytes) ----------------
// "2026-11-24 15:30:05,04.2\n"
const byte REC = 25;

// ---------------- Tipos de alerta y estados de pantalla ----------------
const byte TIPO_NINGUNA = 0, TIPO_BAJO = 1, TIPO_ALTO = 2;
const byte E_MENU = 0, E_VIVO = 1, E_PROMEDIO = 2, E_RANGO = 3, E_MSG = 4,
           E_RELOJ = 5, E_IGNORADAS = 6;  // [V3]

// [V3] Items del menu con nombre, en el orden en que aparecen. Para reordenar
// el menu basta con mover una linea aqui.
enum {
  IT_VIVO,
  IT_IGNORADAS,                           // [V3]
  IT_DUMP,
  IT_PROMEDIO,
  IT_RANGO,
  IT_MODO,
  IT_DALTONISMO,
  IT_SONIDO,                              // [QOL] v2
  IT_RELOJ,                               // [V3]
  N_ITEMS
};
const byte N_PAG_PROM = 3;                // [QOL] +1 pagina "periodo" en Promedio
const byte CH_FLECHAS = 1;                // [QOL] caracter propio del LCD (slot 1; el 0 se confunde con '\0')

#if RTC_MODELO == 1302
// ============================================================
//  [HW] Driver minimo del DS1302 (3 hilos: CLK, DAT, RST; NO es I2C)
//  Tiene los mismos metodos de RTClib que usa el sketch: begin(), now(),
//  adjust() y lostPower(). Registros y tiempos segun la hoja de datos del
//  DS1302 (los mismos que usa la libreria "Rtc by Makuna").
//  Como todo va con digitalWrite, leer la hora tarda ~1.5 ms.
//
//  CLK y DAT pueden compartirse con lineas de datos del LCD paralelo:
//  el DS1302 las ignora mientras RST esta en LOW. Por eso RST nunca se
//  comparte y DAT siempre queda como SALIDA al terminar (LiquidCrystal
//  configura sus pines una sola vez y despues solo usa digitalWrite).
// ============================================================
class Reloj_DS1302 {
 public:
  Reloj_DS1302(byte rst, byte clk, byte dat) : _rst(rst), _clk(clk), _dat(dat) {}

  // Deja el chip "sordo" (RST en LOW). Llamar antes de iniciar el LCD.
  void soltar() {
    digitalWrite(_rst, LOW); pinMode(_rst, OUTPUT);
    digitalWrite(_clk, LOW); pinMode(_clk, OUTPUT);
    pinMode(_dat, OUTPUT);
  }

  // true si el chip responde. El DS1302 no confirma su presencia como uno I2C,
  // asi que se escribe y se relee el ultimo byte de su RAM (dos valores distintos).
  bool begin() {
    soltar();
    escribirReg(0x8E, 0x00);              // quita la proteccion de escritura (WP)
    escribirReg(0x90, 0x00);              // cargador lento APAGADO: la CR2032 no es recargable
    escribirReg(0xFC, 0x5A);
    bool ok = (leerReg(0xFD) == 0x5A);
    escribirReg(0xFC, 0xA5);
    ok = ok && (leerReg(0xFD) == 0xA5);
    escribirReg(0x8E, 0x80);              // vuelve a proteger
    return ok;
  }

  // Bit CH = oscilador detenido (pila agotada o chip nuevo), o fecha sin sentido
  bool lostPower() {
    return (leerReg(0x81) & 0x80) || !now().isValid();
  }

  DateTime now() {
    byte b[8];
    inicio(0xBF);                         // lectura en rafaga: los 8 registros de una vez
    for (byte i = 0; i < 8; i++) b[i] = leerByte();
    fin();
    byte h;
    if (b[2] & 0x80) {                    // modo 12 h (si otro programa lo dejo asi)
      h = deBcd(b[2] & 0x1F) % 12;
      if (b[2] & 0x20) h += 12;           // PM
    } else {
      h = deBcd(b[2] & 0x3F);
    }
    return DateTime(2000 + deBcd(b[6]), deBcd(b[4] & 0x1F), deBcd(b[3] & 0x3F),
                    h, deBcd(b[1] & 0x7F), deBcd(b[0] & 0x7F));
  }

  void adjust(const DateTime& t) {
    escribirReg(0x8E, 0x00);              // quitar WP
    inicio(0xBE);                         // escritura en rafaga: los 8 registros, en orden
    enviar(aBcd(t.second()), false);      // bit CH = 0 -> el oscilador arranca
    enviar(aBcd(t.minute()), false);
    enviar(aBcd(t.hour()), false);        // bit 7 = 0 -> modo 24 h
    enviar(aBcd(t.day()), false);
    enviar(aBcd(t.month()), false);
    enviar(t.dayOfTheWeek() + 1, false);  // 1..7 (el sketch no lo usa)
    enviar(aBcd(t.year() - 2000), false);
    enviar(0x00, false);                  // registro de control
    fin();
    escribirReg(0x8E, 0x80);              // proteger
  }

 private:
  byte _rst, _clk, _dat;

  static byte deBcd(byte v) { return v - 6 * (v >> 4); }
  static byte aBcd(byte v)  { return v + 6 * (v / 10); }

  // 8 bits, el menos significativo primero; el chip lee DAT en la subida de CLK.
  // Si despues viene una lectura, DAT pasa a entrada antes de la ultima bajada,
  // que es cuando el chip empieza a responder (asi nunca hay dos salidas a la vez).
  void enviar(byte v, bool luegoLeer) {
    for (byte i = 0; i < 8; i++) {
      digitalWrite(_dat, v & 1);
      delayMicroseconds(1);
      digitalWrite(_clk, HIGH);
      delayMicroseconds(1);
      if (i == 7 && luegoLeer) pinMode(_dat, INPUT);
      digitalWrite(_clk, LOW);
      delayMicroseconds(1);
      v >>= 1;
    }
  }

  // Cada bit ya esta en DAT (el chip lo puso en la bajada anterior)
  byte leerByte() {
    byte v = 0;
    for (byte i = 0; i < 8; i++) {
      if (digitalRead(_dat)) v |= (1 << i);
      digitalWrite(_clk, HIGH);
      delayMicroseconds(1);
      digitalWrite(_clk, LOW);
      delayMicroseconds(1);
    }
    return v;
  }

  // Comando con bit 0 = 1 es lectura
  void inicio(byte cmd) {
    digitalWrite(_clk, LOW);              // CLK tiene que estar en LOW al subir RST
    pinMode(_dat, OUTPUT);
    digitalWrite(_rst, HIGH);
    delayMicroseconds(4);
    enviar(cmd, cmd & 1);
  }

  // Primero RST a LOW (el chip suelta DAT) y recien ahi DAT vuelve a ser salida
  void fin() {
    digitalWrite(_rst, LOW);
    pinMode(_dat, OUTPUT);
    delayMicroseconds(4);
  }

  byte leerReg(byte cmd) { inicio(cmd); byte v = leerByte(); fin(); return v; }
  void escribirReg(byte cmd, byte v) { inicio(cmd); enviar(v, false); fin(); }
};
#endif

// ---------------- Objetos y variables globales ----------------
#if LCD_I2C
LiquidCrystal_I2C lcd(0x27, 16, 2);       // si un adaptador real no muestra nada, prueba 0x3F
#else
LiquidCrystal lcd(PIN_LCD_RS, PIN_LCD_E, PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);   // [HW]
#endif

#if RTC_MODELO == 1302
Reloj_DS1302 rtc(PIN_DS_RST, PIN_DS_CLK, PIN_DS_DAT);   // [HW]
#elif RTC_MODELO == 1307
RTC_DS1307 rtc;
#else
RTC_DS3231 rtc;
#endif

bool rtcOk = false, sdOk = false;
bool modoPrueba = false;                  // arranca en Produccion
bool daltonismo = false;                  // paleta accesible (se guarda en EEPROM)
bool sonido = true;                       // [QOL] NO se guarda: siempre arranca en ON

int  ultimaX10 = 0;
DateTime ultimaHora;
bool lecturaValida = false, lecturaNueva = false;
unsigned long ultimaMuestra = 0;

byte tipoAlerta = TIPO_NINGUNA;
bool confirmada = false;
unsigned long confirmadaEn = 0;           // [QOL] para el recordatorio
bool algunaVezConfirmada = false;         // [V3] confirmada al menos una vez (aunque luego venga un recordatorio)
byte normalesSeguidas = 0;                // [V3] lecturas normales seguidas durante una alerta
int  extremoX10 = 0;                      // [V3] peor valor de la alerta (minimo si BAJO, maximo si ALTO)
DateTime inicioAlerta, finAlerta;         // [V3] para el registro de alertas

// [V3] Contador de alertas ignoradas. fecha = dia, mes, hora, minuto del INICIO
// de la ultima alerta ignorada.
struct Ignoradas {
  uint16_t n;
  byte fecha[4];
};
Ignoradas ignProd = { 0, { 0, 0, 0, 0 } };     // se guarda en EEPROM
Ignoradas ignPrueba = { 0, { 0, 0, 0, 0 } };   // solo RAM
byte pagIgn = 0;                          // [V3] 0 = contador, 1 = "Borrar contador?"

// [FIX] 'struct EjeJoy' DEBE estar antes de la primera funcion del sketch.
// El IDE de Arduino genera automaticamente los prototipos de todas las funciones
// y los pone arriba del todo; si leerEje(EjeJoy&, bool) aparece alli antes de que
// exista el tipo EjeJoy, el compilador no sabe que es.
struct EjeJoy {
  byte pin;
  bool invertir;
  bool activo;
  unsigned long ultimo;
  unsigned long espera;
};

// [V3] Edicion del reloj: dia, mes, anio, hora, minuto
const byte R_DIA = 0, R_MES = 1, R_ANIO = 2, R_HORA = 3, R_MIN = 4;
int  relVal[5];
byte relCampo = 0;
unsigned long verdeHasta = 0;
bool overlay = false;                     // pantalla de alerta visible
bool buzzerOn = false;

byte estado = E_MENU;
byte estadoTrasMsg = E_MENU;              // [QOL] pantalla a la que vuelve un mensaje
byte itemSel = 0;
byte pagProm = 0;
unsigned long msgHasta = 0;

unsigned long ultimaActividad = 0;        // [QOL] ultimo toque del usuario
bool luzOn = true;                        // [QOL] luz del LCD
unsigned long ultimoIntentoSD = 0;        // [FIX] para espaciar los reintentos

// Resultados del analisis de las ultimas 720 lecturas
byte  resCodigo = 1;                      // 0 ok, 1 sin datos, 2 error SD
int   resN, resProm, resMin, resMax, resBajo, resAlto;
byte  resIni[4], resFin[4];               // [QOL] dia, mes, hora, minuto de la 1a y ultima lectura

// ============================================================
//  Utilidades
// ============================================================
DateTime ahora() {
  if (rtcOk) return rtc.now();
  // [FIX] Sin RTC: 2000-01-01 + tiempo desde el encendido (antes quedaba fijo en 00:00:00)
  return DateTime(2000, 1, 1, 0, 0, 0) + TimeSpan((int32_t)(millis() / 1000UL));
}

const char* archivoLog() {
  return modoPrueba ? "PRUEBA.CSV" : "LOG.CSV";   // prueba no ensucia el log real
}

unsigned long intervaloMs() {
  return modoPrueba ? INTERVALO_PRUEBA_MS : INTERVALO_PROD_MS;
}

// [V3] Archivo del registro de alertas (separado por modo, igual que el log)
const char* archivoAlertas() {
  return modoPrueba ? "ALPRUEBA.CSV" : "ALERTAS.CSV";
}

// [V3] Contador de ignoradas del modo actual
Ignoradas& ign() {
  return modoPrueba ? ignPrueba : ignProd;
}

bool alertaPendiente() {
  return tipoAlerta != TIPO_NINGUNA && !confirmada;
}

// ============================================================
//  [HW] Adaptadores: el resto del sketch no necesita saber que LCD,
//  reloj o buzzer hay conectados.
// ============================================================
void iniciarLCD() {
#if LCD_I2C
  lcd.init();
#else
  lcd.begin(16, 2);
#endif
}

// Con LCD paralelo no queda pin para la luz: queda siempre encendida
void luzLCD(bool on) {
#if LCD_I2C
  if (on) lcd.backlight(); else lcd.noBacklight();
#else
  (void)on;
#endif
}

// true si el reloj perdio la hora (pila agotada o nunca ajustado)
bool relojSinHora() {
#if RTC_MODELO == 1307
  return !rtc.isrunning();                // [FIX] RTC_DS1307 no tiene lostPower()
#else
  return rtc.lostPower();
#endif
}

void buzzer(bool on) {
#if BUZZER_PASIVO
  if (on) tone(PIN_BUZZER, 2000); else noTone(PIN_BUZZER);
#else
  digitalWrite(PIN_BUZZER, on);           // activo: tiene su propio oscilador
#endif
}

// [OPT] Sirve para el LCD y para el Serial (ambos heredan de Print)
void imprimirPpm(Print& p, int x10) {
  p.print(x10 / 10);
  p.print('.');
  p.print(x10 % 10);
}

// ============================================================
//  Sensor (simulado)
// ============================================================
int leerCloro() {
  // TODO: reemplazar por la lectura real del sensor (analogRead + calibracion).
  // Debe devolver ppm x10 (ej. 42 = 4.2 ppm).
  int r = random(100);
  if (r < 70) return random(UMBRAL_BAJO_X10, UMBRAL_ALTO_X10 + 1);  // normal 3.0-5.0
  if (r < 85) return random(10, UMBRAL_BAJO_X10);                   // bajo   1.0-2.9
  return random(UMBRAL_ALTO_X10 + 1, 71);                           // alto   5.1-7.0
}

// ============================================================
//  PUNTO DE ENGANCHE FUTURO: LoRaWAN -> servidor de red -> Telegram
//  Se llama una vez cada vez que aparece una alerta nueva
//  ([QOL] v2: y tambien en cada recordatorio, ver RECORDAR_MS).
// ============================================================
void enviarAlerta(byte tipo, int ppmX10) {
  // (vacia por ahora)
}

// ============================================================
//  Registro en SD
// ============================================================

// [FIX] Conecta (o reconecta) la SD.
//  - Sin 'forzar' lo intenta como maximo cada REINTENTO_SD_MS, porque SD.begin()
//    sin tarjeta puede bloquear hasta ~2 s (en modo prueba eso pasaba cada lectura).
//  - SD.end() es necesario: sin el, SD.begin() siempre falla en el 2o intento
//    porque la raiz quedo "abierta" del intento anterior.
bool asegurarSD(bool forzar) {
  if (sdOk) return true;
  if (!forzar && millis() - ultimoIntentoSD < REINTENTO_SD_MS) return false;
  ultimoIntentoSD = millis();
  SD.end();
  sdOk = SD.begin(PIN_SD_CS);
  return sdOk;
}

// [OPT] Escribe 'v' con exactamente 'n' digitos (ceros a la izquierda) y devuelve
// el puntero al final. Reemplaza a snprintf, que por si solo ocupaba ~1.5 KB de
// flash (espacio que conviene guardar para la libreria LoRaWAN futura).
char* ponerNum(char* p, unsigned int v, byte n) {
  for (byte i = n; i > 0; i--) { p[i - 1] = '0' + v % 10; v /= 10; }
  return p + n;
}

// [OPT] v3: escribe "AAAA-MM-DD HH:MM:SS" (19 caracteres, sin '\0') y devuelve el final
char* ponerFecha(char* p, const DateTime& t) {
  p = ponerNum(p, t.year(), 4);   *p++ = '-';
  p = ponerNum(p, t.month(), 2);  *p++ = '-';
  p = ponerNum(p, t.day(), 2);    *p++ = ' ';
  p = ponerNum(p, t.hour(), 2);   *p++ = ':';
  p = ponerNum(p, t.minute(), 2); *p++ = ':';
  return ponerNum(p, t.second(), 2);
}

bool registroValido(const uint8_t* b) {
  return b[4] == '-' && b[19] == ',' && b[22] == '.' && b[24] == '\n' &&
         isDigit(b[20]) && isDigit(b[21]) && isDigit(b[23]);
}

void guardarLectura() {
  if (!asegurarSD(false)) return;           // [FIX] antes: SD.begin() en cada lectura

  // [OPT] Se arma a mano en vez de snprintf (ver ponerNum). Mismo formato:
  // "2026-11-24 15:30:05,04.2\n"
  int x = constrain(ultimaX10, 0, 999);
  char buf[REC];
  char* p = ponerFecha(buf, ultimaHora);   // [OPT] v3: fecha compartida con el registro de alertas
  *p++ = ',';
  p = ponerNum(p, x / 10, 2);              *p++ = '.';
  p = ponerNum(p, x % 10, 1);              *p   = '\n';

  File f = SD.open(archivoLog(), FILE_WRITE);
  if (!f) { sdOk = false; ultimoIntentoSD = millis(); return; }

  // Si un corte de energia dejo un registro a medias, lo completamos
  // con puntos para que los siguientes queden alineados.
  uint32_t resto = f.size() % REC;
  if (resto) {
    for (uint32_t i = resto; i < (uint32_t)(REC - 1); i++) f.write((uint8_t)'.');
    f.write((uint8_t)'\n');
  }
  f.write((const uint8_t*)buf, REC);
  f.close();
}

// [OPT] Abre el log y se ubica en la primera de las ultimas N_DUMP lecturas.
// Devuelve cuantos registros hay que leer (0 = no hay archivo o esta vacio).
// Siempre se puede llamar f.close() despues (cerrar dos veces es seguro).
uint16_t abrirUltimas(File& f) {
  f = SD.open(archivoLog(), FILE_READ);
  if (!f) return 0;
  uint32_t total = f.size() / REC;
  uint16_t n = total < N_DUMP ? (uint16_t)total : N_DUMP;
  if (n) f.seek((total - n) * REC);
  return n;
}

// [OPT] Escribe las ultimas N_DUMP lecturas validas en 'destino' (un archivo o el Serial).
// Devuelve cuantas copio.
uint16_t copiarUltimas(Print& destino) {
  File src;
  uint16_t n = abrirUltimas(src);
  uint8_t b[REC];
  uint16_t copiados = 0;
  for (uint16_t i = 0; i < n; i++) {
    if (src.read(b, REC) != REC) break;
    if (!registroValido(b)) continue;
    destino.write(b, REC);
    copiados++;
  }
  src.close();
  return copiados;
}

// [QOL] Lee 2 digitos ASCII y guarda dia, mes, hora y minuto de un registro
byte dig2(const uint8_t* p) { return (p[0] - '0') * 10 + (p[1] - '0'); }
void guardarFechaCorta(const uint8_t* b, byte* d) {
  d[0] = dig2(b + 8);  d[1] = dig2(b + 5);     // dia, mes
  d[2] = dig2(b + 11); d[3] = dig2(b + 14);    // hora, minuto
}

// Lee las ultimas N_DUMP lecturas y calcula promedio, min, max y conteos.
byte analizar() {
  resN = 0; resProm = 0; resMin = 9999; resMax = -1; resBajo = 0; resAlto = 0;
  if (!asegurarSD(true)) return 2;          // [FIX] reintenta al momento (quizas recien pusiste la tarjeta)

  File f;
  uint16_t n = abrirUltimas(f);             // [OPT] codigo compartido con copiarUltimas()
  uint8_t b[REC];
  long suma = 0;
  for (uint16_t i = 0; i < n; i++) {
    if (f.read(b, REC) != REC) break;
    if (!registroValido(b)) continue;
    int x = (b[20] - '0') * 100 + (b[21] - '0') * 10 + (b[23] - '0');
    if (resN == 0) guardarFechaCorta(b, resIni);   // [QOL] periodo cubierto
    guardarFechaCorta(b, resFin);
    suma += x;
    resN++;
    if (x < resMin) resMin = x;
    if (x > resMax) resMax = x;
    if (x < UMBRAL_BAJO_X10) resBajo++;
    else if (x > UMBRAL_ALTO_X10) resAlto++;
  }
  f.close();

  if (resN == 0) return 1;
  resProm = (int)((suma + resN / 2) / resN);
  return 0;
}

// Copia las ultimas 720 lecturas a un archivo nuevo MMDDHHMM.CSV
// Devuelve 0 ok, 1 sin datos, 2 error de SD.
byte crearDump(char* nombre) {
  if (!asegurarSD(true)) return 2;          // [FIX] reintenta al momento

  DateTime t = ahora();
  char* p = nombre;                         // [OPT] sin snprintf: "MMDDHHMM.CSV"
  p = ponerNum(p, t.month(), 2);
  p = ponerNum(p, t.day(), 2);
  p = ponerNum(p, t.hour(), 2);
  p = ponerNum(p, t.minute(), 2);
  strcpy(p, ".CSV");

  if (SD.exists(nombre)) SD.remove(nombre);
  File dst = SD.open(nombre, FILE_WRITE);
  if (!dst) return 2;

  dst.print(F("fecha_hora,ppm\n"));
  uint16_t copiados = copiarUltimas(dst);   // [OPT] codigo compartido
  dst.close();
  if (!copiados) { SD.remove(nombre); return 1; }   // [QOL] no deja un dump vacio
  return 0;
}

// ============================================================
//  Alertas y lecturas
// ============================================================
// [V3] Guarda el contador de Produccion en EEPROM (solo cuando cambia: es raro,
// asi que no hay riesgo de desgastarla). El de prueba nunca se guarda.
void guardarIgnoradas() {
  EEPROM.put(EE_IGNORADAS, ignProd);
  EEPROM.update(EE_MARCA_DIR, EE_MARCA);
}

// [V3] Agrega una linea al registro de alertas:
//   inicio,fin,tipo,peor_ppm,estado
//   2026-11-24 15:30:05,2026-11-24 15:42:05,BAJO,1.2,ignorada
// "fin" es la PRIMERA lectura normal (o la que cambio de tipo), no la que cerro.
void registrarAlerta(bool ignorada) {
  if (!asegurarSD(false)) return;
  File f = SD.open(archivoAlertas(), FILE_WRITE);
  if (!f) { sdOk = false; ultimoIntentoSD = millis(); return; }
  if (f.size() == 0) f.print(F("inicio,fin,tipo,peor_ppm,estado\n"));
  char b[20];
  b[19] = '\0';
  ponerFecha(b, inicioAlerta); f.print(b); f.print(',');
  ponerFecha(b, finAlerta);    f.print(b); f.print(',');
  f.print(tipoAlerta == TIPO_BAJO ? F("BAJO,") : F("ALTO,"));
  imprimirPpm(f, extremoX10);
  f.print(ignorada ? F(",ignorada\n") : F(",confirmada\n"));
  f.close();
}

// [V3] Termina la alerta en curso (tipoAlerta todavia tiene el tipo que termina).
// Ignorada = nadie la confirmo NUNCA. Si se confirmo y luego un recordatorio
// quedo sin confirmar, cuenta como confirmada (alguien ya la habia visto).
void cerrarAlerta() {
  bool ignorada = !algunaVezConfirmada;
  if (ignorada) {
    Ignoradas& c = ign();
    if (c.n < 65535) c.n++;
    c.fecha[0] = inicioAlerta.day();  c.fecha[1] = inicioAlerta.month();
    c.fecha[2] = inicioAlerta.hour(); c.fecha[3] = inicioAlerta.minute();
    if (!modoPrueba) guardarIgnoradas();
#if DEBUG_SERIAL
    Serial.print(F("[ALERTA] terminada SIN confirmar. Ignoradas: "));
    Serial.println(c.n);
#endif
  }
  registrarAlerta(ignorada);
}

void evaluarAlerta() {
  byte tipo = TIPO_NINGUNA;
  if (ultimaX10 < UMBRAL_BAJO_X10) tipo = TIPO_BAJO;
  else if (ultimaX10 > UMBRAL_ALTO_X10) tipo = TIPO_ALTO;

  // [V3] Cierre con LECTURAS_CIERRE lecturas normales seguidas. Mientras no se
  // cumplan, la alerta sigue igual (pantalla, LED y buzzer si no esta confirmada).
  if (tipo == TIPO_NINGUNA && tipoAlerta != TIPO_NINGUNA) {
    if (normalesSeguidas == 0) finAlerta = ultimaHora;   // la alerta "termino" aqui
    if (++normalesSeguidas < LECTURAS_CIERRE) return;
  } else {
    // Cambio directo BAJO <-> ALTO: la alerta anterior termina aqui. Si ya habia
    // lecturas normales en medio, su fin ya quedo anotado en la primera de ellas.
    if (tipo != tipoAlerta && tipoAlerta != TIPO_NINGUNA && normalesSeguidas == 0)
      finAlerta = ultimaHora;
    normalesSeguidas = 0;                // volvio a salir de rango: se reinicia la cuenta
  }

  if (tipo != tipoAlerta) {            // alerta nueva, cambio de tipo o fin de alerta
    if (tipoAlerta != TIPO_NINGUNA) cerrarAlerta();   // [V3] registrar la que termina
    tipoAlerta = tipo;
    confirmada = false;
    algunaVezConfirmada = false;         // [V3]
    normalesSeguidas = 0;                // [V3]
    if (tipo != TIPO_NINGUNA) {
      inicioAlerta = ultimaHora;         // [V3]
      extremoX10 = ultimaX10;            // [V3]
#if DEBUG_SERIAL
      Serial.println(tipo == TIPO_BAJO ? F("[ALERTA] cloro BAJO") : F("[ALERTA] cloro ALTO"));
#endif
      enviarAlerta(tipo, ultimaX10);
    }
    return;
  }

  // [V3] Misma alerta que sigue: actualizar el peor valor
  if (tipo == TIPO_BAJO && ultimaX10 < extremoX10) extremoX10 = ultimaX10;
  if (tipo == TIPO_ALTO && ultimaX10 > extremoX10) extremoX10 = ultimaX10;

  if (RECORDAR_MS && tipo != TIPO_NINGUNA && confirmada &&
      millis() - confirmadaEn >= RECORDAR_MS) {
    // [QOL] Recordatorio: la alerta se confirmo pero el cloro sigue fuera de
    // rango demasiado tiempo -> vuelve a quedar pendiente (pantalla + buzzer).
    confirmada = false;
#if DEBUG_SERIAL
    Serial.println(F("[ALERTA] recordatorio: sigue fuera de rango"));
#endif
    enviarAlerta(tipo, ultimaX10);
  }
}

void tomarLectura() {
  ultimaMuestra = millis();
  ultimaX10 = leerCloro();
  ultimaHora = ahora();
  lecturaValida = true;
  lecturaNueva = true;
#if DEBUG_SERIAL
  Serial.print(F("[LECTURA] "));
  imprimirPpm(Serial, ultimaX10);           // [OPT] misma funcion que el LCD
  Serial.println(F(" ppm"));
#endif
  evaluarAlerta();                          // [OPT] antes de la SD: la alerta no espera a la tarjeta
  guardarLectura();
}

// ============================================================
//  Salidas: LED RGB (catodo comun) y buzzer
// ============================================================
void setRGB(bool r, bool g, bool b) {
  digitalWrite(PIN_RGB_R, r);
  digitalWrite(PIN_RGB_G, g);
  digitalWrite(PIN_RGB_B, b);
}

/*
  LED = "necesita atencion?"  (solo una alerta SIN confirmar se muestra como alerta)
  Paleta normal ........ rojo = alerta pendiente, verde = recien confirmada (5 s),
                         azul = nada pendiente
  Paleta daltonismo .... amarillo PARPADEANTE = alerta pendiente, blanco = recien
                         confirmada (5 s), azul = nada pendiente
    (azul/amarillo es el eje que se distingue bien en deuteranopia y protanopia)
  [FIX] Una alerta ya confirmada ya no deja el LED en rojo/amarillo: aunque siga
        "abierta" (el cloro sigue fuera de rango, o faltan LECTURAS_CIERRE lecturas
        normales para cerrarla), el LED vuelve a azul tras el verde. Si el cloro
        sigue mal, el recordatorio (RECORDAR_MS) la vuelve a dejar pendiente.
*/
void actualizarSalidas() {
  unsigned long t = millis();
  bool pendiente = alertaPendiente();
  // [FIX] Una alerta nueva (o un recordatorio) tiene prioridad sobre el verde
  bool verde = !pendiente && (long)(verdeHasta - t) > 0;

  if (pendiente) {
    if (daltonismo) {
      bool on = ((t / 250) % 2 == 0);
      setRGB(on, on, false);
    } else {
      setRGB(true, false, false);
    }
  } else if (verde) {
    setRGB(daltonismo, true, daltonismo);
  } else {
    setRGB(false, false, true);              // [FIX] nada pendiente -> azul
  }

  // Buzzer: suena (intermitente) solo mientras la alerta NO esta confirmada
  // [QOL] ...y el sonido no esta silenciado desde el menu (el LED sigue avisando)
  if (pendiente && sonido) {
    bool on = (t % 500UL) < 250UL;
    if (on != buzzerOn) {
      buzzerOn = on;
      buzzer(on);                            // [HW] pasivo o activo
    }
  } else if (buzzerOn) {
    buzzer(false);
    buzzerOn = false;
  }
}

// ============================================================
//  Entradas: joystick
// ============================================================

// [FIX] Antirrebote real. Antes solo se ignoraban 60 ms despues de presionar,
// asi que el rebote al SOLTAR (si el clic duraba mas de 60 ms) contaba como un
// segundo clic. Ahora el estado tiene que mantenerse REBOTE_MS para aceptarse.
bool botonPresionado() {
  static bool lectura = false, estable = false;
  static unsigned long cambio = 0;
  bool l = digitalRead(PIN_JOY_SW) == LOW;
  if (l != lectura) { lectura = l; cambio = millis(); }
  if (estable != lectura && millis() - cambio >= REBOTE_MS) {
    estable = lectura;
    return estable;                         // evento solo al presionar, no al soltar
  }
  return false;
}

// [QOL] Un eje del joystick. Se generalizo joyDir() para leer tambien HORZ.
// (la definicion de 'struct EjeJoy' esta arriba, junto a 'struct Ignoradas')
EjeJoy ejeY = { PIN_JOY_Y, JOY_INVERTIR_Y != 0, false, 0, 0 };
// En Wokwi HORZ da 1023 a la IZQUIERDA y 0 a la DERECHA: se invierte por defecto
// para que izquierda = -1 (volver) y derecha = +1 (entrar).
EjeJoy ejeX = { PIN_JOY_X, JOY_INVERTIR_X == 0, false, 0, 0 };

// Devuelve -1, 0 o +1. Con 'repetir', mantener el joystick repite el paso:
// el primero es inmediato, luego espera REPETIR_INI_MS y despues cada REPETIR_MS
// (antes era siempre cada 300 ms: lento para recorrer el menu).
int8_t leerEje(EjeJoy& e, bool repetir) {
  int v = analogRead(e.pin);
  int8_t d = 0;
  if (v < 300) d = -1; else if (v > 700) d = 1;
  if (e.invertir) d = -d;
  if (d == 0) { e.activo = false; return 0; }
  unsigned long t = millis();
  if (!e.activo) {
    e.activo = true; e.ultimo = t; e.espera = REPETIR_INI_MS;
    return d;
  }
  if (repetir && t - e.ultimo >= e.espera) {
    e.ultimo = t; e.espera = REPETIR_MS;
    return d;
  }
  return 0;                                 // el eje X no repite: mantener "derecha" no ejecuta 2 veces
}

// ============================================================
//  Pantalla LCD
// ============================================================
void print2(int v) {
  if (v < 10) lcd.print('0');
  lcd.print(v);
}

// [QOL] "dd/mm hh:mm" (15 caracteres con el prefijo de 4)
void imprimirFechaCorta(const byte* f) {
  print2(f[0]); lcd.print('/'); print2(f[1]); lcd.print(' ');
  print2(f[2]); lcd.print(':'); print2(f[3]);
}

void imprimirItem(byte i) {
  switch (i) {
    case IT_VIVO: lcd.print(F("Lectura en vivo")); break;
    // [V3] El contador se ve directo en el menu, sin entrar
    case IT_IGNORADAS: lcd.print(F("Ignoradas: ")); lcd.print(ign().n); break;
    // [QOL] En modo prueba las 720 lecturas son 720 x 2 s = 24 min, no 12 h
    case IT_DUMP: lcd.print(modoPrueba ? F("Crear dump 24m") : F("Crear dump 12h")); break;
    case IT_PROMEDIO: lcd.print(modoPrueba ? F("Promedio 24m") : F("Promedio 12h")); break;
    case IT_RANGO: lcd.print(F("Rango de ppm")); break;
    case IT_MODO: lcd.print(modoPrueba ? F("Modo: PRUEBA 2s") : F("Modo: PROD. 60s")); break;
    case IT_DALTONISMO: lcd.print(daltonismo ? F("Daltonismo: ON") : F("Daltonismo: OFF")); break;
    case IT_SONIDO: lcd.print(sonido ? F("Sonido: ON") : F("Sonido: OFF")); break;   // [QOL]
    case IT_RELOJ: lcd.print(F("Ajustar reloj")); break;                             // [V3]
  }
}

// ============================================================
//  [V3] Ajuste del reloj desde el menu
//    Fecha 24/11/2026      <- dia, mes, anio
//    Hora  15:30   [OK]    <- hora, minuto
//  El cursor parpadeante marca el campo que se esta editando.
// ============================================================
byte diasMes(byte m, int a) {
  if (m == 2) return (a % 4 == 0) ? 29 : 28;           // valido para 2001-2099
  return (m == 4 || m == 6 || m == 9 || m == 11) ? 30 : 31;
}

void dibujarReloj() {
  lcd.clear();
  lcd.print(F("Fecha "));
  print2(relVal[R_DIA]); lcd.print('/'); print2(relVal[R_MES]); lcd.print('/');
  lcd.print(relVal[R_ANIO]);
  lcd.setCursor(0, 1);
  lcd.print(F("Hora  "));
  print2(relVal[R_HORA]); lcd.print(':'); print2(relVal[R_MIN]);
  lcd.print(F(" [OK]"));
  // Columna/fila del ultimo digito de cada campo, para el cursor parpadeante
  static const byte col[5] = { 7, 10, 15, 7, 10 };
  lcd.setCursor(col[relCampo], relCampo >= R_HORA ? 1 : 0);
  lcd.blink();
}

void iniciarReloj() {
  DateTime t = ahora();
  relVal[R_DIA] = t.day();   relVal[R_MES] = t.month(); relVal[R_ANIO] = t.year();
  relVal[R_HORA] = t.hour(); relVal[R_MIN] = t.minute();
  if (relVal[R_ANIO] < 2024) relVal[R_ANIO] = 2026;    // sin hora valida: parte en un anio razonable
  relCampo = R_DIA;
}

// Sube/baja el campo actual dando la vuelta (ej. minuto 59 -> 00)
void cambiarCampo(int8_t d) {
  static const int minimo[5] = { 1, 1, 2024, 0, 0 };
  int maximo[5] = { diasMes(relVal[R_MES], relVal[R_ANIO]), 12, 2099, 23, 59 };
  int v = relVal[relCampo] + d;
  if (v > maximo[relCampo]) v = minimo[relCampo];
  if (v < minimo[relCampo]) v = maximo[relCampo];
  relVal[relCampo] = v;
  // Si cambio el mes o el anio, el dia puede quedar fuera (ej. 31 -> febrero)
  byte dm = diasMes(relVal[R_MES], relVal[R_ANIO]);
  if (relVal[R_DIA] > dm) relVal[R_DIA] = dm;
}

// ============================================================
//  [V3] Pantalla de alertas ignoradas
// ============================================================
void dibujarIgnoradas() {
  lcd.clear();
  Ignoradas& c = ign();
  if (pagIgn == 0) {
    lcd.print(F("Ignoradas: ")); lcd.print(c.n);
    lcd.setCursor(15, 0); lcd.print(modoPrueba ? 'T' : 'P');
    lcd.setCursor(0, 1);
    if (c.n == 0) { lcd.print(F("Ninguna")); return; }
    lcd.print(F("Ult: "));                     // inicio de la ultima ignorada
    print2(c.fecha[0]); lcd.print('/'); print2(c.fecha[1]); lcd.print(' ');
    print2(c.fecha[2]); lcd.print(':'); print2(c.fecha[3]);
  } else {
    lcd.print(F("Borrar contador?"));
    lcd.setCursor(0, 1); lcd.print(F("Pulsar=si <=no"));
  }
}

void dibujarMenu() {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print('>'); imprimirItem(itemSel);
  lcd.setCursor(0, 1); lcd.print(' '); imprimirItem((itemSel + 1) % N_ITEMS);
}

void dibujarVivo() {
  lcd.clear();
  if (!lecturaValida) { lcd.print(F("Sin lectura")); return; }
  lcd.setCursor(0, 0);
  lcd.print(F("Cloro: ")); imprimirPpm(lcd, ultimaX10); lcd.print(F(" ppm"));
  lcd.setCursor(15, 0); lcd.print(modoPrueba ? 'T' : 'P');
  lcd.setCursor(0, 1);
  print2(ultimaHora.hour()); lcd.print(':');
  print2(ultimaHora.minute()); lcd.print(':');
  print2(ultimaHora.second()); lcd.print(' ');
  lcd.print(tipoAlerta == TIPO_BAJO ? F("BAJO")
          : (tipoAlerta == TIPO_ALTO ? F("ALTO") : F("NORMAL")));
  lcd.setCursor(15, 1);
  if (!sdOk)       lcd.print('!');           // '!' = problema con la SD
  else if (!rtcOk) lcd.print('?');           // [QOL] '?' = sin RTC (hora = tiempo desde el encendido)
}

void dibujarAlerta() {
  lcd.noBlink();                            // [V3] por si la alerta tapa el ajuste de reloj
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(tipoAlerta == TIPO_BAJO ? F("!ALERTA: BAJO!") : F("!ALERTA: ALTO!"));
  lcd.setCursor(0, 1);
  imprimirPpm(lcd, ultimaX10); lcd.print(F(" ppm Pulsar"));
}

void dibujarPromedio() {
  lcd.clear();
  if (resCodigo == 2) { lcd.print(F("Error SD")); return; }
  if (resCodigo == 1) { lcd.print(F("Sin datos aun")); return; }
  if (pagProm == 0) {
    lcd.print(F("Prom: ")); imprimirPpm(lcd, resProm); lcd.print(F(" ppm"));
    lcd.setCursor(0, 1);
    lcd.print(F("N:")); lcd.print(resN);
    lcd.print(F(" Fuera:")); lcd.print(resBajo + resAlto);
  } else if (pagProm == 1) {
    lcd.print(F("Min:")); imprimirPpm(lcd, resMin);
    lcd.print(F(" Max:")); imprimirPpm(lcd, resMax);
    lcd.setCursor(0, 1);
    lcd.print(F("Baj:")); lcd.print(resBajo);
    lcd.print(F(" Alt:")); lcd.print(resAlto);
  } else {
    // [QOL] Periodo real que cubren los datos (sirve para ver si hubo cortes:
    // en 12 h sin cortes, Ini y Fin deberian estar separados 12 h).
    lcd.print(F("Ini ")); imprimirFechaCorta(resIni);
    lcd.setCursor(0, 1);
    lcd.print(F("Fin ")); imprimirFechaCorta(resFin);
  }
  // [QOL] Numero de pagina arriba y flechas abajo (antes '>' / '<', que sugerian
  // mover a los lados cuando en realidad se cambiaba con arriba/abajo).
  lcd.setCursor(15, 0); lcd.print(pagProm + 1);
  lcd.setCursor(15, 1); lcd.write(CH_FLECHAS);
}

void dibujarRango() {
  lcd.clear();
  lcd.print(F("Rango normal:"));
  lcd.setCursor(0, 1);
  imprimirPpm(lcd, UMBRAL_BAJO_X10); lcd.print(F(" - "));
  imprimirPpm(lcd, UMBRAL_ALTO_X10); lcd.print(F(" ppm"));
}

void iniciarMensaje() {
  lcd.noBlink();                            // [V3] apaga el cursor del ajuste de reloj
  estado = E_MSG;
  estadoTrasMsg = E_MENU;                   // [QOL] por defecto vuelve al menu (confirmarAlerta lo cambia)
  msgHasta = millis() + MSG_MS;
}

void mensaje(const __FlashStringHelper* l1, const __FlashStringHelper* l2) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(l1);
  lcd.setCursor(0, 1); lcd.print(l2);
  iniciarMensaje();
}

void mensajeRam(const __FlashStringHelper* l1, const char* l2) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(l1);
  lcd.setCursor(0, 1); lcd.print(l2);
  iniciarMensaje();
}

void redibujar() {
  if (estado == E_MSG) estado = estadoTrasMsg;   // un mensaje tapado por una alerta se descarta
  lcd.noBlink();                            // [V3] solo el ajuste de reloj usa el cursor
  switch (estado) {
    case E_MENU:      dibujarMenu();      break;
    case E_VIVO:      dibujarVivo();      break;
    case E_PROMEDIO:  dibujarPromedio();  break;
    case E_RANGO:     dibujarRango();     break;
    case E_RELOJ:     dibujarReloj();     break;   // [V3]
    case E_IGNORADAS: dibujarIgnoradas(); break;   // [V3]
  }
}

// [QOL] Cambia de pantalla y la dibuja
void irA(byte e) {
  estado = e;
  redibujar();
}

void volverMenu() {
  irA(E_MENU);
}

// [QOL] Luz del LCD: encenderla tambien cuenta como actividad
void encenderLuz() {
  if (!luzOn) { luzLCD(true); luzOn = true; }   // [HW]
  ultimaActividad = millis();
}

// [QOL] Reposo: sin tocar nada vuelve a la lectura en vivo y luego apaga la luz.
// Nunca actua con una alerta pendiente.
void revisarInactividad() {
  if (alertaPendiente()) return;
  unsigned long quieto = millis() - ultimaActividad;
  if (REPOSO_MS && quieto >= REPOSO_MS && estado != E_VIVO) irA(E_VIVO);
  // [HW] Con LCD paralelo la luz no se puede apagar: luzOn nunca pasa a false,
  // asi el primer toque no se "pierde" encendiendo una luz que ya estaba encendida.
  if (LCD_I2C && LUZ_MS && luzOn && quieto >= LUZ_MS) { luzLCD(false); luzOn = false; }
}

// ============================================================
//  Menu y logica de interfaz
// ============================================================
// [V3] Guarda la fecha/hora editada (segundos = 0)
void guardarReloj() {
  rtc.adjust(DateTime(relVal[R_ANIO], relVal[R_MES], relVal[R_DIA],
                      relVal[R_HORA], relVal[R_MIN], 0));
#if DEBUG_SERIAL
  Serial.println(F("[RELOJ] ajustado desde el menu"));
#endif
  mensaje(F("Reloj"), F("ajustado"));
}

// [V3] Si hay una alerta activa al cambiar de modo, se cierra y registra en el
// modo en que empezo. (Con alerta PENDIENTE no se puede llegar al menu, asi que
// aqui siempre esta confirmada y nunca suma una "ignorada" falsa.)
void cerrarAlertaPorCambioDeModo() {
  if (tipoAlerta == TIPO_NINGUNA) return;
  finAlerta = ahora();
  cerrarAlerta();
  tipoAlerta = TIPO_NINGUNA;
  confirmada = false;
  algunaVezConfirmada = false;
  normalesSeguidas = 0;
}

void ejecutarItem() {
  switch (itemSel) {                       // [V3] items con nombre (ver enum IT_...)
    case IT_VIVO:
      irA(E_VIVO);
      break;
    case IT_IGNORADAS:                     // [V3]
      pagIgn = 0;
      irA(E_IGNORADAS);
      break;
    case IT_DUMP: {
      char nombre[13];
      lcd.clear(); lcd.print(F("Copiando..."));   // [QOL] el dump tarda; avisa que no se colgo
      byte r = crearDump(nombre);
      if (r == 0)      mensajeRam(F("Dump OK"), nombre);
      else if (r == 1) mensaje(F("Sin datos"), F("para copiar"));
      else             mensaje(F("Error SD"), F("Revise tarjeta"));
      break;
    }
    case IT_PROMEDIO:
      lcd.clear(); lcd.print(F("Calculando..."));  // [QOL] idem
      resCodigo = analizar();
      pagProm = 0;
      irA(E_PROMEDIO);
      break;
    case IT_RANGO:
      irA(E_RANGO);
      break;
    case IT_MODO:
      cerrarAlertaPorCambioDeModo();       // [V3]
      modoPrueba = !modoPrueba;
      if (!modoPrueba) sonido = true;      // [QOL] seguridad: en Produccion el buzzer vuelve a ON
      tomarLectura();                      // lectura inmediata con el nuevo intervalo
      dibujarMenu();
      break;
    case IT_DALTONISMO:
      daltonismo = !daltonismo;
      EEPROM.update(EE_DALTONISMO, daltonismo ? 1 : 0);
      dibujarMenu();
      break;
    case IT_SONIDO:                        // [QOL] silenciar / activar buzzer
      sonido = !sonido;
      dibujarMenu();
      break;
    case IT_RELOJ:                         // [V3]
      if (!rtcOk) { mensaje(F("Sin RTC"), F("no se puede")); break; }
      iniciarReloj();
      irA(E_RELOJ);
      break;
  }
}

void confirmarAlerta() {
  // [QOL] Recordar donde estaba el usuario para volver ahi despues del mensaje
  byte volverA = (estado == E_MSG) ? estadoTrasMsg : estado;
  confirmada = true;
  algunaVezConfirmada = true;              // [V3] ya no cuenta como ignorada
  confirmadaEn = millis();                 // [QOL] para el recordatorio
  verdeHasta = millis() + VERDE_MS;
  overlay = false;
  buzzer(false);                           // [HW]
  buzzerOn = false;
#if DEBUG_SERIAL
  Serial.println(F("[ALERTA] confirmada"));
#endif
  mensaje(F("Alerta"), F("confirmada"));
  estadoTrasMsg = volverA;                 // [QOL] antes siempre volvia al menu
}

// dx: eje horizontal ([QOL]) -1 = izquierda (volver), +1 = derecha (entrar / siguiente)
void manejarUI(bool btn, int8_t dir, int8_t dx) {
  switch (estado) {
    case E_MENU:
      if (dir) {
        itemSel = (itemSel + (dir > 0 ? 1 : N_ITEMS - 1)) % N_ITEMS;
        dibujarMenu();
      } else if (btn || dx > 0) {
        ejecutarItem();
      }
      break;
    case E_VIVO:
      if (btn || dx < 0) volverMenu();
      else if (lecturaNueva) dibujarVivo();
      break;
    case E_PROMEDIO:
      if (btn || dx < 0) volverMenu();
      else if (dir || dx > 0) {
        // [QOL] 3 paginas; arriba/abajo recorren en ambos sentidos, derecha avanza
        int8_t paso = dir ? dir : 1;
        pagProm = (pagProm + (paso > 0 ? 1 : N_PAG_PROM - 1)) % N_PAG_PROM;
        dibujarPromedio();
      }
      break;
    case E_RANGO:
      if (btn || dx < 0) volverMenu();
      break;
    case E_MSG:
      if (btn || dx < 0 || (long)(millis() - msgHasta) >= 0) irA(estadoTrasMsg);
      break;
    case E_RELOJ:                          // [V3]
      if (dir) {
        cambiarCampo(dir);                 // mantener el joystick repite (rapido para los minutos)
        dibujarReloj();
      } else if (btn || dx > 0) {
        if (relCampo == R_MIN) guardarReloj();
        else { relCampo++; dibujarReloj(); }
      } else if (dx < 0) {
        if (relCampo == R_DIA) mensaje(F("Reloj"), F("sin cambios"));
        else { relCampo--; dibujarReloj(); }
      }
      break;
    case E_IGNORADAS:                      // [V3]
      if (pagIgn == 0) {
        if (btn || dx < 0) volverMenu();
        else if (dx > 0 || dir) { pagIgn = 1; dibujarIgnoradas(); }   // arriba/abajo sirve si no hay eje X
      } else {
        if (btn) {
          Ignoradas& c = ign();
          c.n = 0;
          memset(c.fecha, 0, sizeof(c.fecha));
          if (!modoPrueba) guardarIgnoradas();
          mensaje(F("Contador"), F("borrado"));
        } else if (dx < 0 || dir) {
          pagIgn = 0; dibujarIgnoradas();
        }
      }
      break;
  }
}

// ============================================================
//  [QOL] Comandos por monitor serial
//  Escribe el comando y pulsa Enter:
//    d                       vuelca las ultimas 720 lecturas del log activo (CSV)
//    s                       estado (modo, RTC, SD) y estadisticas
//    t 2026-11-24 15:30:00   ajusta el RTC
//    a                       [V3] muestra el registro de alertas (ALERTAS.CSV / ALPRUEBA.CSV)
//    ?                       ayuda
//  OJO: el volcado bloquea mientras transmite (~20 s a 9600 baudios, ~2 s a 115200);
//  durante ese tiempo no se atiende el joystick.
// ============================================================
#if COMANDOS_SERIAL
void ayudaSerial() {
  Serial.println(F("Comandos: d = volcar lecturas | s = estado | a = alertas | ? = ayuda"));
  Serial.println(F("          t AAAA-MM-DD HH:MM:SS = ajustar reloj"));
}

void estadoSerial() {
  Serial.print(F("Modo: ")); Serial.print(modoPrueba ? F("PRUEBA") : F("PRODUCCION"));
  Serial.print(F(" | RTC: ")); Serial.print(rtcOk ? F("OK") : F("ERROR"));
  resCodigo = analizar();                  // (puede reconectar la SD)
  Serial.print(F(" | SD: ")); Serial.println(sdOk ? F("OK") : F("ERROR"));
  Serial.print(F("Alertas ignoradas: ")); Serial.println(ign().n);   // [V3]
  if (resCodigo) { Serial.println(resCodigo == 2 ? F("Error SD") : F("Sin datos")); return; }
  Serial.print(F("N=")); Serial.print(resN);
  Serial.print(F(" prom=")); imprimirPpm(Serial, resProm);
  Serial.print(F(" min=")); imprimirPpm(Serial, resMin);
  Serial.print(F(" max=")); imprimirPpm(Serial, resMax);
  Serial.print(F(" bajo=")); Serial.print(resBajo);
  Serial.print(F(" alto=")); Serial.println(resAlto);
}

void ajustarHora(const char* p) {
  while (*p == ' ') p++;
  // Formato fijo "AAAA-MM-DD HH:MM:SS": revisa que haya digitos donde corresponde
  bool ok = strlen(p) >= 19 && p[0] == '2' && p[1] == '0';
  for (byte i = 0; ok && i < 19; i++) {
    if (i == 4 || i == 7 || i == 10 || i == 13 || i == 16) continue;
    if (!isDigit(p[i])) ok = false;
  }
  DateTime t(p);                           // RTClib entiende este formato
  if (!ok || !t.isValid()) { Serial.println(F("Formato: t 2026-11-24 15:30:00")); return; }
  if (!rtcOk) { Serial.println(F("Sin RTC")); return; }
  rtc.adjust(t);
  Serial.println(F("Reloj ajustado"));
}

void procesarComando(char* c) {
  switch (c[0]) {
    case 'd': case 'D': {
      if (!asegurarSD(true)) { Serial.println(F("Error SD")); break; }
      Serial.println(F("fecha_hora,ppm"));
      uint16_t n = copiarUltimas(Serial);
      Serial.print(F("# ")); Serial.print(n); Serial.println(F(" lecturas"));
      break;
    }
    case 's': case 'S': estadoSerial(); break;
    case 'a': case 'A': {                  // [V3] registro de alertas completo
      if (!asegurarSD(true)) { Serial.println(F("Error SD")); break; }
      File f = SD.open(archivoAlertas(), FILE_READ);
      if (!f) { Serial.println(F("Sin alertas registradas")); break; }
      while (f.available()) Serial.write(f.read());
      f.close();
      break;
    }
    case 't': case 'T': ajustarHora(c + 1); break;
    default: ayudaSerial(); break;
  }
}

// Junta caracteres sin bloquear; procesa la linea al recibir Enter
void leerSerial() {
  static char buf[24];
  static byte n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (n) { buf[n] = '\0'; procesarComando(buf); n = 0; }
    } else if (n < sizeof(buf) - 1) {
      buf[n++] = ch;
    }
  }
}
#endif

// ============================================================
//  setup / loop
// ============================================================
void setup() {
#if RTC_MODELO == 1302
  rtc.soltar();                             // [HW] RST en LOW antes de que el LCD use D7/D8
#endif
  pinMode(PIN_RGB_R, OUTPUT);
  pinMode(PIN_RGB_G, OUTPUT);
  pinMode(PIN_RGB_B, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_JOY_SW, INPUT_PULLUP);
  setRGB(false, false, true);

#if USAR_SERIAL
  Serial.begin(BAUDIOS);
#endif

  iniciarLCD();                             // [HW] I2C o paralelo
  luzLCD(true);
  // [QOL] Caracter propio: flechas arriba/abajo (se usa en "Promedio")
  byte flechas[8] = { 0x04, 0x0E, 0x1F, 0x00, 0x1F, 0x0E, 0x04, 0x00 };
  lcd.createChar(CH_FLECHAS, flechas);
  lcd.clear();                              // createChar deja el cursor en la CGRAM
  lcd.setCursor(0, 0); lcd.print(F("Monitor de cloro"));
  lcd.setCursor(0, 1); lcd.print(F("Iniciando..."));

  rtcOk = rtc.begin();
  if (rtcOk && relojSinHora()) {            // [FIX] antes rtc.lostPower(): no existe en RTC_DS1307
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));   // hora de compilacion
  }

  // [HW] Antes era analogRead(A3), un pin al aire. En la placa real A3 es la E del
  // LCD, asi que la semilla sale de la hora, micros() y el ruido del joystick.
  randomSeed(ahora().unixtime() ^ micros() ^ analogRead(PIN_JOY_Y));
  sdOk = SD.begin(PIN_SD_CS);
  ultimoIntentoSD = millis();               // [FIX]
  daltonismo = (EEPROM.read(EE_DALTONISMO) == 1);
  // [V3] Contador de ignoradas: solo se lee si la EEPROM ya tiene el formato v3
  // (una EEPROM nueva viene llena de 0xFF y daria 65535 ignoradas).
  if (EEPROM.read(EE_MARCA_DIR) == EE_MARCA) EEPROM.get(EE_IGNORADAS, ignProd);

  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(F("RTC:")); lcd.print(rtcOk ? F("OK") : F("ERROR"));
  lcd.setCursor(0, 1); lcd.print(F("SD: ")); lcd.print(sdOk ? F("OK") : F("ERROR"));
  delay(1500);

#if COMANDOS_SERIAL
  ayudaSerial();
#endif

  tomarLectura();
  volverMenu();
  ultimaActividad = millis();               // [QOL]
}

void loop() {
  if (millis() - ultimaMuestra >= intervaloMs()) tomarLectura();

#if COMANDOS_SERIAL
  leerSerial();                             // [QOL]
#endif

  bool btn = botonPresionado();
  int8_t dir = leerEje(ejeY, true);
#if JOY_USAR_X
  int8_t dx = leerEje(ejeX, false);         // [QOL]
#else
  int8_t dx = 0;
#endif

  // [QOL] Luz del LCD: una alerta pendiente siempre la enciende. Si estaba
  // apagada, el primer toque solo la enciende y no hace nada mas (asi no
  // ejecutas algo a ciegas).
  if (alertaPendiente() && !luzOn) encenderLuz();
  if (btn || dir || dx) {
    bool dormida = !luzOn;
    encenderLuz();
    if (dormida) { btn = false; dir = 0; dx = 0; }
  }
  revisarInactividad();

  if (alertaPendiente()) {
    if (btn) {
      confirmarAlerta();                       // el boton solo confirma mientras hay alerta
    } else if (!overlay || lecturaNueva) {
      overlay = true;
      dibujarAlerta();
    }
  } else {
    if (overlay) { overlay = false; redibujar(); }
    manejarUI(btn, dir, dx);
  }

  lecturaNueva = false;
  actualizarSalidas();
}
