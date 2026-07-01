#include <WiFi.h>
#include "ESPAsyncWebServer.h"
#include <ArduinoJson.h>

#include "display.h"
#include "status.h"
#include "web.h"

AsyncWebServer server(80);

const char *ssid = "Peu 2.4G";
const char *password = "P3drin@Wifi";

void setup()
{
  Serial.begin(115200);

  initDisplay();

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
  }

  drawStatusScreen();

  server.on("/",
            HTTP_GET,
            [](AsyncWebServerRequest *request)
            {
              request->send(
                  200,
                  "text/html",
                  index_html);
            });

  server.on(
      "/api/status",
      HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      NULL,
      [](AsyncWebServerRequest *request,
         uint8_t *data,
         size_t len,
         size_t index,
         size_t total)
      {
        DynamicJsonDocument doc(256);

        deserializeJson(
            doc,
            (char *)data);

        String status =
            doc["status"];

        if (status == "livre")
          setStatus(LIVRE);

        if (status == "reuniao")
          setStatus(REUNIAO);

        if (status == "ausente")
          setStatus(AUSENTE);

        if (status == "nao_perturbe")
          setStatus(NAO_PERTURBE);

        drawStatusScreen();

        request->send(
            200,
            "application/json",
            "{\"ok\":true}");
      });

  server.begin();

  Serial.println(
      WiFi.localIP());
}

void loop()
{
}