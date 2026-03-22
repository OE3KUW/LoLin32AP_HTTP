/***************************************************************************************
//
//             L o L i n   3 2   A c c e s s   P o i n t   H T T P 
//
//                                                                    қuran march 2026
***************************************************************************************/
#include <Arduino.h>
#include <WiFi.h>

#define LED 5

const char* ssid = "LoLin32AP_HTTP";
const char* pw   = "";

WiFiServer serverWiFi(80);
IPAddress lclIP(192,168,2,219);
IPAddress gateway(192,168,2,1);
IPAddress subnet(255,255,255,0);

// -----------------------------
// Globale Zustände
// -----------------------------
String ledStatus = "off";
String lastCommand = "-";
String lastError   = "-";
String demoText    = "Noch nichts gespeichert";
int requestCounter = 0;

// -----------------------------
// Hilfsstruktur für HTTP
// -----------------------------
struct HttpRequest
{
    String method;
    String path;
    String version;
    String headers;
    String body;
    int contentLength;
};

// -----------------------------
// Funktionsprototypen
// -----------------------------
bool readHttpRequest(WiFiClient& client, HttpRequest& req);
void handleRequest(WiFiClient& client, const HttpRequest& req);

void sendHtmlPage(WiFiClient& client);
void sendStatusJson(WiFiClient& client);

void sendResponse(
    WiFiClient& client,
    int statusCode,
    const String& statusText,
    const String& contentType,
    const String& body,
    bool addLength = true
);

void send204(WiFiClient& client);
void setLedOn();
void setLedOff();
String extractValueFromBody(const String& body, const String& key);
void printRequestToSerial(const HttpRequest& req);

// =====================================================================================
// setup
// =====================================================================================
void setup()
{
    Serial.begin(115200);
    delay(300);

    pinMode(LED, OUTPUT);
    digitalWrite(LED, HIGH);   // bei vielen LoLin32: HIGH = aus, LOW = an
    ledStatus = "off";

    Serial.println();
    Serial.println("Start: LoLin32 HTTP Lern- und Debug-Server");

    WiFi.softAP(ssid, pw, 1, 0, 5);
    delay(1000);
    WiFi.softAPConfig(lclIP, gateway, subnet);

    Serial.print("AP IP-Adresse: ");
    Serial.println(lclIP);

    serverWiFi.begin();
    Serial.println("HTTP-Server gestartet");
    Serial.println("Im Browser aufrufen: http://192.168.2.219/");
}

// =====================================================================================
// loop
// =====================================================================================
void loop()
{
    WiFiClient client = serverWiFi.available();

    if (client)
    {
        Serial.println();
        Serial.println("==================================================");
        Serial.println("Neuer Client verbunden");

        HttpRequest req;
        if (readHttpRequest(client, req))
        {
            requestCounter++;
            printRequestToSerial(req);
            handleRequest(client, req);
        }
        else
        {
            lastError = "Fehler beim Lesen der HTTP-Anfrage";
            sendResponse(client, 400, "Bad Request", "text/plain; charset=utf-8",
                         "400 Bad Request\r\nDie HTTP-Anfrage konnte nicht sauber gelesen werden.\r\n");
        }

        client.stop();
        Serial.println("Client disconnected");
        Serial.println("==================================================");
    }

    delay(1);
}

// =====================================================================================
// HTTP einlesen
// =====================================================================================
bool readHttpRequest(WiFiClient& client, HttpRequest& req)
{
    req.method = "";
    req.path = "";
    req.version = "";
    req.headers = "";
    req.body = "";
    req.contentLength = 0;

    String line = "";
    unsigned long startMs = millis();

    // -----------------------------
    // Request-Line lesen
    // z. B. GET / HTTP/1.1
    // -----------------------------
    while (client.connected() && millis() - startMs < 3000)
    {
        if (client.available())
        {
            char c = client.read();

            if (c == '\n')
            {
                line.trim();
                break;
            }
            if (c != '\r')
            {
                line += c;
            }
        }
    }

    if (line.length() == 0)
    {
        return false;
    }

    int p1 = line.indexOf(' ');
    int p2 = line.indexOf(' ', p1 + 1);

    if (p1 < 0 || p2 < 0)
    {
        return false;
    }

    req.method  = line.substring(0, p1);
    req.path    = line.substring(p1 + 1, p2);
    req.version = line.substring(p2 + 1);

    // -----------------------------
    // Header lesen
    // Ende bei Leerzeile
    // -----------------------------
    while (client.connected() && millis() - startMs < 3000)
    {
        String headerLine = "";

        while (client.connected() && millis() - startMs < 3000)
        {
            if (client.available())
            {
                char c = client.read();

                if (c == '\n')
                {
                    break;
                }
                if (c != '\r')
                {
                    headerLine += c;
                }
            }
        }

        if (headerLine.length() == 0)
        {
            break; // Header zu Ende
        }

        req.headers += headerLine + "\n";

        String lower = headerLine;
        lower.toLowerCase();

        if (lower.startsWith("content-length:"))
        {
            String num = headerLine.substring(headerLine.indexOf(':') + 1);
            num.trim();
            req.contentLength = num.toInt();
        }
    }

    // -----------------------------
    // Body lesen, falls vorhanden
    // -----------------------------
    if (req.contentLength > 0)
    {
        while ((int)req.body.length() < req.contentLength && client.connected() && millis() - startMs < 3000)
        {
            while (client.available() && (int)req.body.length() < req.contentLength)
            {
                req.body += (char)client.read();
            }
        }
    }

    return true;
}

// =====================================================================================
// Anfrage behandeln
// =====================================================================================
void handleRequest(WiFiClient& client, const HttpRequest& req)
{
    // -----------------------------
    // GET /
    // HTML-Seite
    // -----------------------------
    if (req.method == "GET" && req.path == "/")
    {
        lastCommand = "GET /";
        sendHtmlPage(client);
        return;
    }

    // -----------------------------
    // GET /status
    // JSON-Status
    // -----------------------------
    if (req.method == "GET" && req.path == "/status")
    {
        lastCommand = "GET /status";
        sendStatusJson(client);
        return;
    }

    // -----------------------------
    // GET /led/on
    // -----------------------------
    if (req.method == "GET" && req.path == "/led/on")
    {
        lastCommand = "GET /led/on";
        setLedOn();
        sendResponse(client, 200, "OK", "text/plain; charset=utf-8",
                     "LED wurde per GET eingeschaltet.\r\n");
        return;
    }

    // -----------------------------
    // GET /led/off
    // -----------------------------
    if (req.method == "GET" && req.path == "/led/off")
    {
        lastCommand = "GET /led/off";
        setLedOff();
        sendResponse(client, 200, "OK", "text/plain; charset=utf-8",
                     "LED wurde per GET ausgeschaltet.\r\n");
        return;
    }

    // -----------------------------
    // POST /text
    // Body z. B. value=Hallo
    // -> 201 Created
    // -----------------------------
    if (req.method == "POST" && req.path == "/text")
    {
        lastCommand = "POST /text";

        String value = extractValueFromBody(req.body, "value");

        if (value.length() == 0)
        {
            lastError = "POST /text ohne value";
            sendResponse(client, 400, "Bad Request", "text/plain; charset=utf-8",
                         "400 Bad Request\r\nErwartet z. B. value=Hallo\r\n");
            return;
        }

        demoText = value;
        sendResponse(client, 201, "Created", "text/plain; charset=utf-8",
                     "201 Created\r\nText gespeichert: " + demoText + "\r\n");
        return;
    }

    // -----------------------------
    // PUT /led
    // Body z. B. state=on oder state=off
    // -> 200 OK
    // -----------------------------
    if (req.method == "PUT" && req.path == "/led")
    {
        lastCommand = "PUT /led";

        String state = extractValueFromBody(req.body, "state");

        if (state == "on")
        {
            setLedOn();
            sendResponse(client, 200, "OK", "text/plain; charset=utf-8",
                         "200 OK\r\nLED per PUT auf ON gesetzt.\r\n");
            return;
        }
        else if (state == "off")
        {
            setLedOff();
            sendResponse(client, 200, "OK", "text/plain; charset=utf-8",
                         "200 OK\r\nLED per PUT auf OFF gesetzt.\r\n");
            return;
        }
        else
        {
            lastError = "PUT /led mit ungültigem state";
            sendResponse(client, 400, "Bad Request", "text/plain; charset=utf-8",
                         "400 Bad Request\r\nErlaubt: state=on oder state=off\r\n");
            return;
        }
    }

    // -----------------------------
    // DELETE /text
    // -> 204 No Content
    // -----------------------------
    if (req.method == "DELETE" && req.path == "/text")
    {
        lastCommand = "DELETE /text";
        demoText = "";
        send204(client);
        return;
    }

    // -----------------------------
    // GET /demo500
    // absichtlicher Serverfehler-Demo
    // -----------------------------
    if (req.method == "GET" && req.path == "/demo500")
    {
        lastCommand = "GET /demo500";
        lastError = "Absichtlich erzeugter Demo-Fehler";
        sendResponse(client, 500, "Internal Server Error", "text/plain; charset=utf-8",
                     "500 Internal Server Error\r\nDies ist ein absichtlich erzeugter Demo-Fehler.\r\n");
        return;
    }

    // -----------------------------
    // Pfad existiert, aber Methode falsch
    // -----------------------------
    if (req.path == "/led")
    {
        sendResponse(client, 405, "Method Not Allowed", "text/plain; charset=utf-8",
                     "405 Method Not Allowed\r\nFuer /led ist hier nur PUT vorgesehen.\r\n");
        return;
    }

    if (req.path == "/text")
    {
        sendResponse(client, 405, "Method Not Allowed", "text/plain; charset=utf-8",
                     "405 Method Not Allowed\r\nFuer /text sind hier POST und DELETE vorgesehen.\r\n");
        return;
    }

    // -----------------------------
    // sonst: 404
    // -----------------------------
    sendResponse(client, 404, "Not Found", "text/plain; charset=utf-8",
                 "404 Not Found\r\nPfad nicht gefunden: " + req.path + "\r\n");
}

// =====================================================================================
// HTML-Seite
// =====================================================================================
void sendHtmlPage(WiFiClient& client)
{
    int sec = (millis() / 1000) % 60;
    int min = (millis() / (1000 * 60)) % 60;

    String body = "";
    body += "<!DOCTYPE html>";
    body += "<html><head>";
    body += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">";
    body += "<title>LoLin32 HTTP Debug</title>";
    body += "<style>";
    body += "body{font-family:Arial;text-align:center;background:#f5f5f5;}";
    body += ".box{background:white;max-width:760px;margin:20px auto;padding:20px;border-radius:12px;}";
    body += ".btn{display:inline-block;padding:12px 24px;margin:6px;border-radius:8px;text-decoration:none;color:white;font-size:20px;}";
    body += ".on{background:#cc0000;}";
    body += ".off{background:#00aa00;}";
    body += ".info{background:#3366cc;}";
    body += ".warn{background:#8844aa;}";
    body += "</style></head><body>";

    body += "<div class='box'>";
    body += "<h1>LoLin32 HTTP Lernserver</h1>";
    body += "<p><b>Zeit:</b> " + String(min) + ":" + (sec < 10 ? "0" : "") + String(sec) + "</p>";
    body += "<p><b>LED:</b> " + ledStatus + "</p>";
    body += "<p><b>Letztes Kommando:</b> " + lastCommand + "</p>";
    body += "<p><b>Letzter Fehler:</b> " + lastError + "</p>";
    body += "<p><b>Gespeicherter Text:</b> " + demoText + "</p>";

    body += "<h2>GET-Beispiele</h2>";
    body += "<p><a class='btn on' href='/led/on'>GET /led/on</a>";
    body += "<a class='btn off' href='/led/off'>GET /led/off</a>";
    body += "<a class='btn info' href='/status'>GET /status</a></p>";

    body += "<h2>Hinweise fuer POST / PUT / DELETE</h2>";
    body += "<p>Diese Methoden testest du am besten mit curl oder Postman.</p>";
    body += "<pre style='text-align:left;white-space:pre-wrap;'>";
    body += "POST   /text   Body: value=Hallo\\n";
    body += "PUT    /led    Body: state=on  oder state=off\\n";
    body += "DELETE /text\\n";
    body += "GET    /demo500\\n";
    body += "</pre>";

    body += "<p><a class='btn warn' href='/demo500'>GET /demo500</a></p>";
    body += "</div></body></html>";

    sendResponse(client, 200, "OK", "text/html; charset=utf-8", body);
}

// =====================================================================================
// JSON-Status
// =====================================================================================
void sendStatusJson(WiFiClient& client)
{
    String body = "{\n";
    body += "  \"led\": \"" + ledStatus + "\",\n";
    body += "  \"lastCommand\": \"" + lastCommand + "\",\n";
    body += "  \"lastError\": \"" + lastError + "\",\n";
    body += "  \"demoText\": \"" + demoText + "\",\n";
    body += "  \"requestCounter\": " + String(requestCounter) + "\n";
    body += "}\n";

    sendResponse(client, 200, "OK", "application/json; charset=utf-8", body);
}

// =====================================================================================
// Allgemeine HTTP-Antwort
// =====================================================================================
void sendResponse(
    WiFiClient& client,
    int statusCode,
    const String& statusText,
    const String& contentType,
    const String& body,
    bool addLength
)
{
    client.print("HTTP/1.1 ");
    client.print(statusCode);
    client.print(" ");
    client.println(statusText);

    client.println("Connection: close");
    client.println("Cache-Control: no-cache");
    client.print("Content-Type: ");
    client.println(contentType);

    if (addLength)
    {
        client.print("Content-Length: ");
        client.println(body.length());
    }

    client.println();
    client.print(body);

    Serial.print("Antwort gesendet: ");
    Serial.print(statusCode);
    Serial.print(" ");
    Serial.println(statusText);
}

void send204(WiFiClient& client)
{
    client.println("HTTP/1.1 204 No Content");
    client.println("Connection: close");
    client.println("Cache-Control: no-cache");
    client.println();
    Serial.println("Antwort gesendet: 204 No Content");
}

// =====================================================================================
// LED
// =====================================================================================
void setLedOn()
{
    digitalWrite(LED, LOW);
    ledStatus = "on";
}

void setLedOff()
{
    digitalWrite(LED, HIGH);
    ledStatus = "off";
}

// =====================================================================================
// Form-Body sehr einfach auswerten
// erwartet z. B. value=Hallo oder state=on
// =====================================================================================
String extractValueFromBody(const String& body, const String& key)
{
    String search = key + "=";
    int p = body.indexOf(search);
    if (p < 0) return "";

    String value = body.substring(p + search.length());

    int amp = value.indexOf('&');
    if (amp >= 0) value = value.substring(0, amp);

    value.replace("+", " ");
    value.trim();
    return value;
}

// =====================================================================================
// Debug-Ausgabe auf Serial
// =====================================================================================
void printRequestToSerial(const HttpRequest& req)
{
    Serial.println("----- HTTP REQUEST BEGIN -----");
    Serial.print("Methode : ");
    Serial.println(req.method);
    Serial.print("Pfad    : ");
    Serial.println(req.path);
    Serial.print("Version : ");
    Serial.println(req.version);
    Serial.print("BodyLen : ");
    Serial.println(req.contentLength);

    Serial.println("--- Header ---");
    Serial.println(req.headers);

    Serial.println("--- Body ---");
    Serial.println(req.body);

    Serial.println("----- HTTP REQUEST END -------");
}