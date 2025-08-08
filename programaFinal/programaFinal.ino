#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <ESP8266HTTPClient.h>  
#include <SPI.h>

#include <OneWire.h>
#include <DallasTemperature.h>
#define ID_APARATO 31

const int CS_PIN = D8;
const int MOSI_PIN = D7;
const int MISO_PIN = D6;
const int CLK_PIN = D5;

const char* ssid = "*******";
const char* password = "***********";

const char* host = "script.google.com";
const int httpsPort = 443;
WiFiClientSecure cliente;

OneWire oneWireObj(D4);
DallasTemperature sonda(&oneWireObj);

String GAS_ID = "************************************************************************";

const unsigned long T_ENVIOS = 300000; //300000 = 5 minutos
const int TAM_SERIE = 500;
const int TS_SENSOR = 20;

float Irms;
float temp;

const float ref_1 = 0.0;
const float ref_2 = 4.48;
const float ref_3 = 8.75;
const float med_1 = 30.0;
const float med_2 = 169.0;
const float med_3 = 333.0;
const float umbral = 1400;

float promTemperatura;
int temperaturaN;

float promCorriente;
int corrienteN;

void setup()
{
  Serial.begin(115200);
  conectarWiFi();
  pinMode(CS_PIN, OUTPUT);
  digitalWrite(CS_PIN, HIGH);
  SPI.begin();
  sonda.begin();
  pinMode(D3,OUTPUT);
  pinMode(D4,OUTPUT);
  digitalWrite(D4,HIGH);
  digitalWrite(D4,HIGH);
}

void loop()
{
  actualizar();
}

float leerSerie()
{
  float IminA;
  float ImaxA;
  float IminB;
  float ImaxB;
  IminA = 5000;
  IminB = 5000;
  ImaxA = 0;
  ImaxB = 0;
  float serie[TAM_SERIE];
  unsigned long momentumSerie = micros();
  for(int i=0;i<TAM_SERIE;i++)
  {
    momentumSerie = micros();
    float corriente = leerMCP3208(0);
    serie[i] = corriente;
    if(corriente<umbral)
    {
      if(corriente<IminB)
      {
        IminB = corriente;
      }
      if(corriente>ImaxB)
      {
        ImaxB = corriente;
      }
    }
    else
    {
      if(corriente<IminA)
      {
        IminA = corriente;
      }
      if(corriente>ImaxA)
      {
        ImaxA = corriente;
      }
    }
    while(micros()-momentumSerie < TS_SENSOR)
    {

    }
  }
  float lectura;
  lectura = ImaxA - IminA;
  if(ImaxB - IminB > lectura)
  {
    lectura = ImaxB - IminB;
  }
  return escalarIrms(lectura);
}

void enviarDatos()
{
  String corriente_str =  String(promCorriente);
  String temperatura_str =  String(promTemperatura);
  String string_id = String(ID_APARATO);
  String url = "/macros/s/" + GAS_ID + "/exec?ID=" + string_id + "&I=" + corriente_str + "&T=" + temperatura_str;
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

float escalarIrms(float corriente_)
{
  float Irms_;
  if(corriente_ < med_2)
  {
    /* (21.7 , 0.0) -> (402.42 , 4.46) */
    Irms_ = (ref_2-ref_1)/(med_2-med_1)*(corriente_-med_1) + ref_1;
  }
  else
  {
    /* (med_2 , ref_2) -> (med_3 , ref_3) */
    Irms_ = (ref_3-ref_2)/(med_3-med_2)*(corriente_-med_2) + ref_2;
  }
  if(Irms_ < 0)
  {
    Irms_ = 0;
  }
  return Irms_;
}

float leerDS18B20()
{
  sonda.requestTemperatures();
  float temp= sonda.getTempCByIndex(0);
  return temp;
}

void actualizar()
{
  static unsigned long momentumEnvios = 0;
  if(millis() - momentumEnvios > T_ENVIOS)
  {
    if (WiFi.status() == WL_CONNECTED)
    {
      enviarDatos();
      momentumEnvios = millis();
      temperaturaN = 0;
      corrienteN = 0;
      promTemperatura = 0;
      promCorriente = 0;
    }
    else
    {
      Serial.println("No conectado");
      conectarWiFi();
    }
  }
  else
  {
    float tempActual = leerDS18B20();
    promTemperatura = (promTemperatura*temperaturaN + tempActual) / ++temperaturaN;
    float serieActual = leerSerie();
    promCorriente = (promCorriente*corrienteN + serieActual) / ++corrienteN;
  }
}
