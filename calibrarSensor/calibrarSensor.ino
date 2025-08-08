#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <ESP8266HTTPClient.h>
#include <SPI.h>

#define ID_APARATO 3

const int CS_PIN = D8;
const int MOSI_PIN = D7;
const int MISO_PIN = D6;
const int CLK_PIN = D5;

const float SENSITIVITY = 0.066;
const float V_REF = 5.0;
const int ADC_MAX_VALUE = 4095;
const float OFFSET = 2556;

/* reemplaza por tus credenciales */
const char* ssid = "*******";
const char* password = "***********";

const char* host = "script.google.com";
const int httpsPort = 443;
WiFiClientSecure cliente;

/* Reemplaza por el ID de tu app script  */
String GAS_ID = "**************************************************************************";

const int TAM_SERIE = 500;
const int TS_SENSOR = 20;

String serieStr;
int serieN;

void setup()
{
  Serial.begin(115200);
  conectarWiFi();
  pinMode(CS_PIN, OUTPUT);
  digitalWrite(CS_PIN, HIGH);
  SPI.begin();
  delay(1000);
}

void loop()
{
  if (WiFi.status() == WL_CONNECTED)
  {
    float Vrms = leerSerie();
    enviarDatos(Vrms);
  }
  else
  {
    Serial.println("No conectado");
    conectarWiFi();
  }
  delay(5000);
}

float leerSerie()
{
  float serie[TAM_SERIE];
  unsigned long Ts = 200;
  int filtroN = 0;
  serieStr = "";
  float prom = 0;
  float promCuad = 0;
  unsigned long momentumSerie = micros();
  for(int i=0;i<TAM_SERIE;i++)
  {
    momentumSerie = micros();
    float corriente = leerMCP3208(0);
    serieStr += String(corriente);
    serieStr += ";";
    if(corriente>-30)
    {
      serie[filtroN] = corriente;
      filtroN += 1;
    }
    while(micros()-momentumSerie < TS_SENSOR) 
    {
      
    }
  }
  if(filtroN>0)
  {
    prom = 0;
    for (int i = 0; i < filtroN; i++)
    {
      prom += serie[i];
    }
    prom = prom / (float)filtroN;
    for (int i = 0; i < filtroN; i++)
    {
      serie[i] = serie[i] - prom;
      promCuad = promCuad + serie[i]*serie[i];
      //serieStr += String(serie[i]);
      //serieStr += ";";
    }
    promCuad = sqrt(promCuad / (float)filtroN);
  }
  else
  {
    prom     = -30;
    promCuad = -30;
  }
  Serial.println(serieStr);
  return promCuad;
}

void enviarDatos(float promCuad_)
{
  String url = "/macros/s/" + GAS_ID + "/exec?N=" + String(ID_APARATO) + "&SERIE=" + serieStr;
  WiFiClientSecure cliente;
  HTTPClient http;
  cliente.setInsecure();
  http.begin(cliente, host, httpsPort, url);
  int httpCode = http.GET();
  if (httpCode == 200)
  {
    Serial.println("Datos enviados!");
  }
  else
  {
    Serial.println("Error: " + String(httpCode));
  }
  http.end();
}

void conectarWiFi()
{
  Serial.print("Conectando");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
  {
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("Conectado exitosamente a: ");
  Serial.println(ssid);
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  Serial.println();
  cliente.setInsecure();
}

int leerMCP3208(int canal_)
{
  if (canal_ < 0 || canal_ > 7)
  {
    return -1;
  }
  digitalWrite(CS_PIN, LOW); // Selecciona el chip
  byte command = 0b11000000 | (canal_ << 3);
  SPI.transfer(command);
  byte highByte = SPI.transfer(0x00);
  byte lowByte = SPI.transfer(0x00);
  digitalWrite(CS_PIN, HIGH);
  int result = ((highByte & 0x01) << 10) | (lowByte << 2);
  digitalWrite(CS_PIN, LOW);
  SPI.transfer(0x01);
  byte highBits = SPI.transfer((0x08 | canal_) << 4);
  byte lowBits = SPI.transfer(0x00);
  digitalWrite(CS_PIN, HIGH);
  result = ((highBits & 0x0F) << 8) | lowBits;
  return result;
}
