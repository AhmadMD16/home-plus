# Home+ 0.34.3 · Inofficiellt testbygge för webOS

Installera över 0.34.2 med webOS Dev Manager på Mac via Apps → Install. Gör först en säkerhetskopia under Allmänt → Säkerhetskopiering. Avbryt om verktyget ber dig ta bort befintlig appdata. App-ID är com.github.pbalazaar.homeplus. Inga ändringar av firmware, autostart eller Home-knapp ingår i uppdateringen.

IPK SHA-256 är 75f0da4f8bcc976c2d036385225f92161eedc47402a0b5d6beffcd033f6b48eb.

## Testa på TV:n

1. Öppna vädret med OK eller pekaren. Panelen använder kontrollcentrets placering och rörelse. Kontrollera de fem dagarnas nederbördsrisk och temperaturer med upp och ned. Stäng med Tillbaka. Testa även minskad rörelse. Samma vädercache används som tidigare.
2. Välj Inställningar → Skärm och OLED → Ingångar på Hem. Ingångsrad ska vara på. Tryck OK på den port där JBL sitter. Kontrollera att genvägen försvinner, att ljudet fortsätter och att TV BOX finns kvar. Inställningen följer porten inklusive eventuella CEC-enheter. Markera igen för att återställa.
3. Prova att dölja alla inklusive Live TV, navigera mellan appar och återaktivera en port. Kontrollera val, inloggningar och layout efter omstart.

## Lokala tester

Godkända tester omfattar native-sviten, 44 tjänstetester, 320 Node-tester, paketkontroll, integration med simulerade webOS-tjänster, export och återställning samt uppgradering av testdata från 0.34.2 med bevarade testinloggningar och layout. Videon visar en körning av datorbygget med exempeldata och redigerade visningstider. Installationen, verkliga signaler, Magic Remote och bildfrekvens på TV återstår att verifiera.

## Prestanda

Medianer för 0.34.2 och 0.34.3 med SDL2 och mjukvarurenderad GLES2 i Linux, 1920 × 1080 med väder aktiverat. 20 starter och 8 fulla testsekvenser per version. Tjänsten var redan igång. Navigation avser rendering av 192 bildrutor per version, inte tid från knapp till TV-bild. Värdena varierade mellan körningarna.

Appikoner visades 10 ms tidigare. Navigation tog 0,43 ms mer per bildruta och inställningar 3,14 ms mer. Vädret krävde 20,7 % mindre tid per bildruta under de första 15 öppningsrutorna. Kontrollcentrets fjäderrörelse tar fler steg till helt stilla läge, 44 jämfört med 15 vid simulering i 60 Hz. Totalerna nedan är datorns arbetstid för alla steg utan bildsynk. Rådata finns i tools/private-checks/weather-0343/raw.

Kolumnerna visar mätning, antal per version, tidigare median, ny median och procentuell förändring. Tider i ms, rader med suffixet frames anger antal bildrutor.

~~~
first_frame 20 130.9553 129.7786 -0.9
icons_visible 20 176.3065 166.3215 -5.7
cc_warm 8 1.0913 1.0808 -1.0
home 8 18.9983 19.9567 5.0
horizontal 96 17.7445 18.1072 2.0
navigation 192 19.2846 19.7152 2.2
vertical 96 23.4046 22.5526 -3.6
control 96 30.4583 30.7917 1.1
first_pages 16 2.7539 3.1651 14.9
settings 96 33.8487 36.9922 9.3
categories 640 0.0042 0.0041 -2.9
rebuild 640 0.0047 0.005 5.7
open_weather 8 3.4638 3.8579 11.4
forecast 120 16.9365 13.4337 -20.7
open_to_rest_frames 8 15.0 44.0 193.3
open_to_rest 8 260.7768 630.393 141.7
fold 96 15.4614 13.0253 -15.8
close_to_rest_frames 8 12.0 25.0 108.3
close_to_rest 8 187.1131 306.6882 63.9
~~~
