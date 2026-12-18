# Værskjerm med MQTT

[English](../README.md) · Norsk bokmål

![Norsk værbilde med fiktive målinger og døgnvarsel](display-nb.png)

Skjermen våkner, henter siste lagrede værmelding fra MQTT og tegner bildet.
E-papiret beholder bildet når skjermen går i dyp hvile.

## Bytt språk

1. Trykk **RESET**. Oppsettet krever minst 35 % anslått batterinivå.
2. Skann QR-koden eller koble mobilen til det midlertidige nettet
   `epd-…` med de åtte sifrene på skjermen.
3. Bli på nettet selv om mobilen varsler at det mangler internett.
   Åpne **http://192.168.4.1** innen fem minutter.
4. Velg **Norsk bokmål** eller **English** øverst i skjemaet.
   Teksten på mobilen endres med én gang.
5. Behold nettverk og innlogging. Trykk **Lagre og vis været**.
   Skjermen starter på nytt med det valgte språket.

Nye installasjoner starter på engelsk. Oppgraderer du fra 0.1.0 uten å
slette en gyldig profil, beholder du norsk. Du trenger ikke to ulike
fastvarefiler. Stedsnavn, kilde, tidssone og MQTT-data påvirkes ikke.

## Første installasjon

Bruk **RockBase NM-EPD-420** med ESP32-S3, 16 MB flash, PSRAM og
trefargepanelet **GDEY042Z98** (400 × 300). Andre paneler kan ha andre
drivere. Kontroller merkingen før du laster opp. Bruk et kompatibelt
batteri med beskyttelseskrets. Spenningen kontrolleres også på USB.

Du trenger et passordbeskyttet 2,4 GHz Wi-Fi-nett, en MQTT-server og en
avsender som publiserer med `retain`. Home Assistant er valgfritt.
MQTT bruker ukryptert TCP. Bruk bare et betrodd lokalnett, og gi skjermen
egen innlogging med minst mulig tilgang. Innstillingene lagres lokalt på kortet.

**Bygg og last opp** med PlatformIO Core, USB-datakabel og stabil strøm.
Ta sikkerhetskopi først. Kjør fra prosjektmappen:

```sh
pio run -e mqtt-weather
pio run -e mqtt-weather -t upload
```

**Send en testmelding** med Python 3.11 eller nyere. Erstatt
`mqtt.example` med serveradressen din. Ved behov angir du innlogging via
miljøvariablene `MQTT_USER` og `MQTT_PASSWORD`.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install paho-mqtt==2.1.0
python station/publish.py --demo --host mqtt.example --topic weather/demo
```

Åpne oppsettet som beskrevet ovenfor. Oppgi Wi-Fi og velg innlogging under
**Tilkobling**. Under **Sted og værserver** fyller du inn stedsnavn,
MQTT-server, port (normalt 1883) og emnet `weather/demo`. Porttest alene
henter ikke været. Velg **Lagre og vis været**.

Testprogrammet sender én melding. I vanlig drift bør avsenderen publisere
ferske data jevnlig. Se [meldingsformat og valgfri MET-avsender](mqtt.md).

## Batteri og oppdatering

- Over 30 %: kl. 07 og 19 lokal tid.
- 11–30 %: kl. 07.
- Ved 10 % eller mindre: ladebeskjed hvis spenningen tillater det,
  deretter ingen planlagt oppvåkning. Trykk RESET etter lading.

Uten gyldig klokke bruker skjermen intervaller på 12 eller 24 timer og
markerer at alderen på dataene er ukjent. For å hente været med én gang
trykker du RESET, venter til oppsettsbildet er klart og trykker USER.

Batteriprosenten er et anslag. Dyp hvile er ikke et fysisk batterivern.
