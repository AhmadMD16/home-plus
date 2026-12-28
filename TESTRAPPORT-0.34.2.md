# Home+ 0.34.2 · Väder direkt i hemskärmen

Inofficiell testversion för rootade LG-tv med webOS. App-ID är com.github.pbalazaar.homeplus. Jämförelseversionen är 0.34.1 fix 1.

## Installation på Mac

1. Spara en säkerhetskopia från Allmänt → Säkerhetskopiering i den nuvarande versionen. Den vanliga exporten undantar inloggningsuppgifter och hemligheter.
2. Välj din TV i webOS Dev Manager. Välj Apps → Install och öppna HomePlus-0.34.2.ipk. Installera över din nuvarande 0.34.1. Behåll appen installerad och avbryt om installationsverktyget kräver att data ska raderas.
3. Öppna Home+. Flytta fokus till klockan, gå åt vänster till vädret och tryck OK, eller klicka på vädret med Magic Remote. Tryck Tillbaka för att fälla ihop rutan.

Paketets SHA-256 är `bc3432c16b461212848c5cf0899906dc64a738864208979ae9d14f4e034f8808`.

## Vad som ändrats

Väderutan utgår från samma plats som syns på hemskärmen. Det övre högra hörnet ligger kvar när rutan växer åt vänster och nedåt. Väderikonen följer med in i rubriken. Dagens väder, temperaturer och nederbördsrisk visas med samma femdygnsdata som tidigare.

Öppningens tidsinställning är 240 ms och stängningens är 190 ms. En snabb tryckning på Tillbaka vänder rörelsen från det aktuella läget. Tryck OK under stängningen för att öppna igen. En piltangent direkt efter Tillbaka går vidare till hemskärmen. Minskad rörelse ger direkt växling. Den övriga navigeringen och övriga animationer använder samma kod som tidigare.

Prognosen använder befintlig vädercache och renderingsloop. Öppningen skapar ingen ny väderförfrågan, timer eller bakgrundstjänst. Fokuseffekten på 1,6 sekunder startar inte om när samma väderknapp får tillbaka fokus efter stängning. I båda versionerna registrerades 24 uppladdade texturer vid första OK för testprognosen. Båda hade noll nya texturuppladdningar under själva öppnings- och stängningsrörelsen efter OK.

## Jämförelse med 0.34.1 fix 1

Lokala medianer i Linux med SDL2, OpenGL ES, Mesa i mjukvaruläge med fyra rendertrådar, 1920 × 1080, svenska menyer, Jönköping, simulerat väder och 14 testappar. Versionerna kördes omväxlande. Varje version startades 24 gånger, varav 12 fullständiga prov med vädret aktiverat. 288 navigeringsbilder per version.

| Mätning | 0.34.1 fix 1 | 0.34.2 |
|---|---:|---:|
| Första bild från lokal processstart | 105,24 ms | 101,35 ms |
| Appikoner och data för kontrollcentret klara | 139,80 ms | 138,28 ms |
| Navigering, alla piltangenter i provet | 16,32 ms/bild | 15,82 ms/bild |
| Horisontell navigering | 14,44 ms/bild | 14,44 ms/bild |
| Vertikal navigering | 18,39 ms/bild | 19,55 ms/bild |
| Kontrollcenter | 24,25 ms/bild | 25,26 ms/bild |
| Inställningar | 29,36 ms/bild | 30,26 ms/bild |
| Hantering av OK för vädret, CPU-tid | 3,50 ms | 3,53 ms |
| Första 15 bildrutorna vid öppning | 14,92 ms/bild | 14,74 ms/bild |
| Första 12 bildrutorna vid stängning | 12,96 ms/bild | 13,07 ms/bild |
| Från öppning till vila | 39 bildrutor | 15 bildrutor |
| Från stängning till vila | 98 bildrutor | 12 bildrutor |

Resultatet för antalet bildrutor upprepades i samtliga 12 prov per version. Den nya versionen behövde 62 % färre bildrutor fram till vila vid öppning och 88 % färre vid stängning. Den gamla stängningen inkluderar den automatiska ljuseffekten efter att prognosen försvunnit. Båda använder ett simulerat tidssteg på 1/60 sekund. Vila är första gången renderaren slutar begära nästa bildruta.

Tidsvärdena varierade mellan körningarna. Den samlade medianen för navigering var något lägre. Vertikal navigering, kontrollcenter och inställningar tog omkring 1 ms mer per bild i den här körningen. Mätningarna visar ingen säker generell hastighetsvinst. De kan heller inte garantera samma hastighet på TV:n. Antalet färre bildrutor gäller just vädret. Det är ingen procentsats för hela Home+ eller för knapptryckning till synligt resultat.

[Mätdata, källkod för testverktygen och metod](tools/private-checks/weather-0342/README.md)

## Kontroller

- IPK-kontrollen godkände version, appidentitet, 102 paketposter och ARM-programmen för app och tjänst.
- Alla 44 tjänstetester och alla 320 Node-tester godkändes. Native-testerna inklusive båda inmatningsvarianterna, tillståndsproven och ett separat test av blandad text och emoji godkändes.
- Testerna för navigering och appens tillstånd kördes också med AddressSanitizer och UBSan. De godkändes. LeakSanitizer kunde inte köras under testmiljöns processövervakning. Separata kontroller av texturantalet visade att prognosens egna texturer släpptes vid stängning.
- I den simulerade webOS-miljön behölls inställningar, väderort, layout och testuppgifter för inloggningar genom uppgraderingen. Export och återläsning provades med testdata.
- 21 vyer utanför väderprognosen klarade projektets bildjämförelse. I Om syntes ändringen av versionsnumret. Rutan testades även med stor text, hög kontrast, minskad rörelse, snabba omvändningar, datauppdatering mitt i rörelsen och misslyckad väderhämtning.
- Videon kommer från programmets lokala renderare med simulerade vädervärden och appikoner. Den visar animationens förlopp med stillbildspauser och är inget prestandaprov på en TV.

## Kvar att verifiera på TV:n

Kontrollera att inställningar och inloggningar finns kvar, att orten syns och att både OK, pekaren och Tillbaka fungerar under snabb användning. Prova gärna även under en pågående väderuppdatering. Verklig starttid, fjärrkontrollens fördröjning, bildflyt på LG:s grafikprocessor och hämtning av aktuella vädervärden behöver verifieras på din fysiska TV.
