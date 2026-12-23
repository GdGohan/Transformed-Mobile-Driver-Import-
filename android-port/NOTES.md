# Sonic & All-Stars Racing Transformed op Android (arm64): stand van zaken

Basis: de decompilatie [Re-Transformed](https://github.com/Tyaap/Re-Transformed) (tak `enhanced`) in `../Re-Transformed`.

## Aanpak
- Spelcode wordt gebouwd als echte ARM64-code met 32-bits pointers (`arm64_32`). Daardoor kloppen alle structuren met de spelbestanden zonder die om te zetten.
- Het resultaat is `build/game.macho`. Een eigen lader (`host/loader.cpp`) zet dat onder de 4 GB in het Android-proces.
- `host/` levert wat het spel van Windows en de C-bibliotheek verwacht (`kernel`, `user`, `crt`, `d3d9`). Wat het spel zelf moet hebben (printf, C++-runtime, opslag) staat in `guest/src/`.
- Direct3D 9 gaat via DXVK 3.2.1 naar Vulkan (`build/dxvk/libdxvk_d3d9.so`), met een eigen vensterlaag in `host/wsi_android.cpp`.

## Bouwen
Steeds in deze volgorde, en altijd `< /dev/null` erachter (anders kan python op invoer blijven wachten):
- `python build_guest.py '<deel van een pad>' -v` (alleen die bronbestanden; zonder iets erachter alles, ongeveer 3 minuten). Er moet "0 failed" staan, anders linkt het vorige resultaat stilletjes mee.
- `python link_guest.py` ("0 errors"), `python build_host.py` (lader, geluid, films, vensterlaag)
- `python -I build_dxvk.py -i` (moet "163/163 sources" zeggen; volgt ook gewijzigde headers)
- `sh refresh_shaders.sh` na een wijziging in de tekst van een eigen shader: alle varianten worden vooraf op de pc gemaakt (`shader_variants.py`, `make_shaders.py`), want Android heeft geen Direct3D-compiler
- `python build_apk.py install` (haalt eerst met `take_out.py` weg wat van SEGA is, bouwt, ondertekent met `../release-key/sasrt.jks` en zet de app op de telefoon)
- `python check_apk.py` (moet zonder "NOT FIT" eindigen: er zit niets van het spel in de app)

De app zelf mag gedeeld worden; de spelbestanden, en wat de app er op de telefoon van maakt, niet.

`-fms-volatile` in `build_guest.py` moet blijven: het spel gebruikt `volatile` tussen threads en rekent op de volgorde die Microsofts compiler geeft.
`-mcpu=generic+lse` hoort daarbij: zonder die vlag gebruikt de compiler `ldapr`, en dat kent de emulator niet (SIGILL).

## Valkuil: vergrendelde buffers
Het spel schrijft in een kopie onder de 4 GB. Bij `Unlock` gaat alleen het vergrendelde stuk naar de echte buffer. Op Windows mag code buiten dat stuk schrijven zonder dat het opvalt, hier levert dat rommel in beeld op. Het origineel doet dat op twee plekken, die zijn hersteld: het water (`Water13Renderable_Platform.cpp`, aantallen in plaats van bytes) en de exemplaren van modellen (`SlModel.cpp`, 24 in plaats van 48 bytes). Bij nieuwe grafische fouten hier eerst kijken. `h_BufferUsed` vertelt de host hoeveel er van een grote buffer echt beschreven is.

## Draaien in de emulator
- Starten: `%LOCALAPPDATA%\Android\Sdk\emulator\emulator.exe -avd sasrt -gpu host -no-snapshot -crash-report-mode never`
- `sh run_emu.sh <seconden> [VAR=waarde ...] [-- argumenten]`; het logboek komt in `build/run.log`. Argumenten hebben een streepje nodig: `-noaudio -touch`.
- `sh crash.sh` (belangrijkste regels), `python shots.py [kolommen] [eerste] [laatste]` (plaatjes van `SASRT_SHOTS=<seconden>` op één vel), `python glitch.py` (telt beelden met felle, vlakke kleurvlekken; groen fruit in het laadscherm en de paarse boot tellen ten onrechte mee), `python make_shaders.py` (compileert shaders die het spel tijdens het draaien vroeg, op de pc).
- `SASRT_TOUCH="start,x,y,x2,y2,seconden;..."` zet vingers neer (x en y in duizendsten van het beeld). Het kale programma (`run_emu.sh`) toont de knoppen alleen met `-- -touch` erachter; de app geeft dat altijd mee.
- `SASRT_D3D_STATS=1` toont de duurste Direct3D-aanroepen per beeld.
- Testschakelaars van het spel zelf: `SartTestHooks.h`, bijvoorbeeld `SART_SKIPINTRO=1 SART_AUTORACE=1 SART_AUTOHUD=1`.
- `sh gpu_errors.sh <seconden>`: fouten van de NVIDIA-driver in Windows. Hoort 0 te zijn. Zo niet: emulator starten met `-vulkan-validation print`.

## Touchbesturing: iOS tegenover Windows
Uit de knoppentabel in de iOS-app (`ControlSchemeList::Init_Touch`) en die van Windows (`g_ControlMappings_AltControl2`). Beide komen uit dezelfde code.

| | Windows | iOS |
|---|---|---|
| Gas | automatisch (`AssistPedals`) | automatisch (`GetAutoThrottleLevel`) |
| Sturen | stuurknop | stuurknop |
| Drift/rem | eigen knop | eigen knop |
| Stunt | aparte knop, ver slepen (0,75) | snel vegen op de driftknop (zie onder) |
| Item | knop, richting met de stuurknop omhoog/omlaag | knop, richting door te vegen op de knop zelf (0,12) |
| All-Star | via de itemknop | aparte knop, kopen met ringen of sterren |
| Achteruitkijken | knop | niet in het racescherm |
| Pauze | knop | knop |

Gekozen en ingebouwd: de knoppen van iOS zelf, met plek, animaties en bediening (afgezet tegen twee schermafbeeldingen van de gebruiker, 4:3 en 16:9).
- `python touch_ios.py` maakt `build/touch_ios.tex` uit de eigen IPA; `run_emu.sh` zet het in de spelmap. Het bevat spelbeelden van SEGA: niet publiceren of meesturen. Zonder dit bestand houden de knoppen de Windows-plaatjes en staat er een regel in het logboek.
- `TouchPictures.h` laadt het bestand samen met het pakket van het racescherm. `TouchLayout.h` heeft de plekken (volgens de iOS-formule hieronder, vanaf de echte schermhoeken), `TabletObject.cpp` de animaties.
- Animaties, 60 beeldjes per seconde: in 10 beeldjes naar rood en terug bij indrukken, binnenschuiven in 10, de blauwe bol groeit in 10 als er een item komt, pijlen boven en onder het item in een lus van 150 zolang het item voor- en achteruit kan. Zonder item: een donkere schijf met een plus.
- Drift, rem en stunts zitten op de grote knop; stunts door snel te vegen (`StuntSwipe.h`, onder). Item: tik = gewoon, omhoog = vooruit, omlaag = achteruit (`TouchSwipe.h`). De wachttijd voor "vasthouden" telt per getekend beeld, zodat een haperend beeld geen veeg opeet.
- Hersteld: het stuurknopje kon niet opzij bewegen (verwisselde hoekpunten in `HUDInstance.cpp`), en op een breed scherm lagen de raakvlakken naast de knoppen.
- Weggelaten: de All-Star-knop (betaald op iOS), de losse stuntknop en achteruitkijken (staan niet in het racescherm van iOS).
- Kantelbesturing gebruikt nog de Windows-indeling.

## Racescherm van iOS (plek, rondeteller, meldingen, naamplaatjes)
- `hud_ios.py` (draait mee met `touch_ios.py`) zet de iOS-onderdelen om naar `build/hud_ios.bin`; `HudOverlay.h` zet ze voor die van Windows. Zonder dat bestand blijft het Windows-racescherm staan.
- Formules uit het iOS-programma zelf (de symbolen zitten erin):
  - Het scherm is 1024 x 768 en houdt zijn pixelmaat, in het midden (`SiffRendererEm::Initialise`, `m_SumoToolChopSides`). Op 1136 x 640 is dat schaal 1,2.
  - De ankers hebben eigen plekken voor 4:3, 3:2 en 16:9; de dichtstbijzijnde schermvorm wint (`HUDManager::SetupAspectAnchors`). Breder dan 16:9 krijgt dus de 16:9-plekken; hier schuiven ze mee naar de echte schermrand.
  - De onderdelen van naamplaatje 1 tot 9 heten op iOS `_1` tot `_9` en op Windows `_0` tot `_8` (plaatje 0 heeft geen nummer). `hud_ios.py` (`TAG_PARTS`) zet dat om; zonder dat hing het gezicht, de naam en de levensbalk bij de verkeerde racer. Alle 35 racers hebben een eigen gezicht, behalve Charmy Bee en de ongebruikte plek (ook op Windows niet). `SART_EVENTLIST` noemt ze nu ook.
  - Naamplaatje: schaal van het spel x 1,2, en x 1,25 waar levens getoond worden (`HUDObject_NameTag::UpdateMainObject`).
  - Melding rechts: schuift zo ver als de tekst breed is (`HUDObject_ScoringMoveText::Update`).
  - iOS verschuift de knoppen daarna iets naar waar je duimen neerkomen (`TabletObject::MovePosition`); hier ook.
- De introductie van de baan (balk, logo, "TAP TO CONTINUE") en het tijdritpaneel van de World Tour zijn ook van iOS. Weggelaten: de infoknop in de introductie (uitleg van de betaalde versie). De Japanse iOS-versie heeft zelf geen "tik om door te gaan".
- Het tijdenpaneel van de gewone tijdrit (Time Attack) blijft dat van de pc. In het iOS-programma zit nog wel oude code voor die stand (`HUDObject_GMTimeAttack`), maar in het iOS-scherm ontbreekt de groep `TIME_ATTACK`; er staan alleen losse resten die nergens aan hangen (`PB_ICON`, `TIME_CENTRAL_TOTAL`, ...). Ook is in het programma geen keuzemenu voor die stand gevonden. De tijdritten van de World Tour bestaan op iOS wel; dat paneel is overgezet.
- De blauwe knop toonde op iOS zelf een rood randje; dat is hier alleen aan de rand weggehaald.
- Testschakelaars: `SART_HUDTEST=1` toont na de start alle meldingen achter elkaar, `SART_ONELAP=1` maakt een race van een ronde.

## Getest in de emulator (22 december 2026, Android 16, x86_64 met ARM64-vertaling, RTX 4060)
- `test/lowguest.cpp`: arm64_32-code draait onder de 4 GB in een 64-bits proces en roept de host aan. De aanpak klopt dus.
- `test/dxvk_triangle.cpp`: DXVK tekent een vlak met DXT1-textuur, de pixels kloppen en 10 van 10 beelden komen aan.
- `test/touch_swipe_test.cpp`: tik, vasthouden, omhoog en omlaag vegen, ook kort en bij trage beelden (12 gevallen).
- `test/stunt_swipe_test.cpp`: vasthouden, langzaam schuiven, snel vegen in vier richtingen, naast de knop (16 gevallen).
- `test/vkcaps.cpp`: toont wat de Vulkan-driver kan. Als eerste draaien op een echte telefoon.
- Volledige herbouw: 1342 van 1342 bestanden, daarna alles hieronder met die versie.
- Race (Ocean View, beeld voor beeld opgeslagen): 75 beelden, geen kapotte. Voor het herstel van de waterbuffer was om en om een beeld kapot.
- Normale start zonder testschakelaars, alleen met aanraking: titel, meldingen (geen Steam, automatisch opslaan, opslagbestand maken) en hoofdmenu.
- Race met `-touch`: knoppen in beeld, automatisch gas, sturen met de vinger, van de baan vallen en teruggezet worden.
- Fouten van de NVIDIA-driver: 0 in al deze runs.
- Snelheid in de emulator: 4 tot 7 beelden per seconde in een race (ARM-vertaling). Dat zegt niets over een telefoon.
- In een race getest, 16:9 en 20:9: sturen, drift, vier stuntrichtingen, item tikken en omhoog/omlaag vegen, pauze.
- Racescherm van iOS op 16:9 en 20:9: plekwissel, ronde 2, laatste ronde, "FINISHED!" en melding rechts (met `SART_HUDTEST`), "WRONG WAY!", en via de gewone menu's. Vergeleken met een iOS-video van de gebruiker.
- De vastloper van 22 december ("the render ring has been full") is opgelost.
- De balk "EXIT GAME" stond alleen in beeld bij races met de testschakelaar: die springt van het titelscherm naar de race en sloeg het weghalen over. Hersteld in `cTitleScreen.cpp`.

## DXVK-aanpassingen
`host/vk_compat.cpp` vervangt VK_KHR_maintenance5/6, load_store_op_none en nullDescriptor als de driver ze niet heeft.
Een leeg textuurslot krijgt een zwart plaatje; eerst bleef het leeg en dat gaf GPU-fouten die de emulator lieten crashen.
Shaders krijgen er een eigen module als maintenance5 ontbreekt.
Een venster op Android krijgt RGBA8 (BGRA bestaat er niet).

### Stunts op de driftknop: de regel van iOS
Gelezen uit `ReadControl` van het iOS-programma (0x3271d0). De eerste versie nam alleen het getal 0,12 over en telde elke verschuiving, hoe langzaam ook; daardoor deed de boot in Ocean View stunts tijdens het driften.
- Afstand = lengte van de veeg / (0,3 x schermbreedte; bij ons de breedte van het 16:9-vlak). Drempel 0,12 x 1,1 (die 1,1 geldt op iOS voor elk toestel behalve een iPad): ongeveer 4 % van de breedte.
- Het telt alleen als stunt bij een snelheid van 0,75 per seconde of meer, dus de drempel binnen 0,18 s. Langzamer verschuift alleen het beginpunt.
- Rust de duim (langer dan 0,25 s, minder dan 0,05), dan begint de meting opnieuw. De tijd loopt pas als de vinger echt beweegt (10 duizendsten) of na 0,6 s.
- Het beginpunt moet op de knop liggen. Een veeg geldt een enkele spelstap.
- Gemeten met een langzaam schuivende duim: oude regel 435 van 435 stappen een stunt, nieuwe 0; drie snelle vegen gaven elk een stunt. Een heel korte veeg vlak na lang vasthouden kan op iOS en dus ook hier gemist worden.

### All-Star op de itemknop
De ster komt niet uit de itemweergave (`HUD_OBJ_WEAPON_V2`) maar uit `HUD_OBJ_STARBAR_V2`. Beide hebben op Windows hetzelfde midden, dus de indeling zet ze samen op de itemknop. Items zonder richting (All-Star, boost, schild, blast, handschoen en de aanval van de eerste plaats) hebben geen pijltjes, zoals `HUDObject_TabletWeapon::SetPrimaryWeapon` op iOS (0x45278c).

### De knop van de stick
Hij werd in de spelstap van 60 Hz gezet en gaat nu bij elk getekend beeld naar de nieuwste plek van de vinger (`GameStatePlayGame_KnobFrameUpdate`, `SlTouchPad_Platform::GetNewestPosition`). Het sturen zelf blijft in de spelstap. Dat alleen hielp nauwelijks. De echte oorzaak van het haperen: Android bundelt de vingerbewegingen op de maat van het scherm (ongeveer 60 per seconde), en dat loopt soms niet gelijk met het getekende beeld.
`GameActivity.onTouchEvent` vraagt daarom bij elke aanraking `requestUnbufferedDispatch`. Gemeten op de telefoon met een gelijkmatige veeg, rond 570 beelden: eerst 16 keer stil en 16 sprongen, met de nieuwste plek per beeld 14 en 15, met directe doorgifte 0 en 3.

## Touchbesturing: techniek
- Auto-gas zit in de originele code: `BehaviourHuman::AssistPedals` met `m_steerAssist` (standaard 1.0 bij touch en kantelen).
- De host levert aanrakingen als WM_TOUCH aan en geeft `touch` als opdrachtregel-argument mee.

## De echte telefoon en de snelheid (23 december 2026)
Motorola Edge 70 Pro (Mali-G720 MC8, 2772x1272). **60 beelden per seconde op volle resolutie zolang het toestel koel is**: 3 minuten race in de echte app, bijna steeds 59-60, toestel 35,6 graden. Wordt het toestel ongeveer 40 graden, dan niet (zie de warmtetest verderop). Zonder limiet 65-71. Op 22 december was dat nog 38 en daarna 52.

Wat het verschil maakte, zonder zichtbaar beeldverlies:
- **Lichtberekening in een stap** (`guest/src/SlSceneOnePass.cpp`, `guest/include/SlSceneOnePass.h`): zon met schaduw, omgevingslicht, donkere hoekjes en mist samen, lucht overgeslagen. Kan het niet (meer zonnen, gedeeld scherm), dan de vier stappen van het origineel. `SART_ONEPASS=0` uit, `=2` vergelijkt (`lit_compare.py`), `=3` paars waar niets komt.
- **Halve precisie waar het spel dat aangeeft** (`d3d9.useFP16`), behalve voor alles wat naar een textuurpositie leidt (`KeepCoordinatesPrecise` in `d3d9_shader.cpp`): anders korrelt chroom.
- **Minder losse rondes over het hele beeld**: diepte in een vaste indeling (`SASRT_DEPTHSHARED`), kopie + water + doorzichtig in een, randverzachting + HUD in een, schaduwkaart in een keer gewist.
- Natuurkunde weer op 60 Hz en water/modellen/spiegelingen op het niveau van het origineel; hints aan het systeem voor de klok.
- DXVK bewaart vertaalde programma's op de telefoon; het versienummer bevat nu een som van de vertaler, dus na een wijziging vervallen ze vanzelf.

Meten (stil, paneel kort aan op laagste stand): `SECS=27 sh app_bench.sh "SASRT_FULLHZ=1 SART_FRAMECAP=0"`, daarna `sh passlist.sh 0.2` voor de tijd per ronde. Beeld op steeds hetzelfde moment: `sh pic.sh <naam> [VAR=waarde]`. Verandert de tekst van een eigen shader: `sh one_shaders.sh`. Telefoon: `phone.sh start|on|off|state|restore` (oude instellingen in `phone_before.txt`).

### Tweede ronde (nacht van 22 op 23 december): de zware banen
Meten per baan: `sh app_tracks.sh "2,1"` (zonder limiet), `sh allcap.sh` (alle twintig zoals gespeeld, uitkomst in `build/allcap.txt`). Rondes op een bepaald beeld: `python passat.py <log> <beeld>`. Varianten om de beurt in een race: `SART_LIGHTWAYS=...` met `ways.py`. Klok en warmte: `sh clock.sh <sec> <stap>`. Lichtstap wijzigen, vergelijken en meten in een keer: `sh tryit.sh <wegen> <banen>`.

Wat hielp:
- **Onnodig wachten weg** (`getShaderPipelineStages` in `dxvk_device.cpp`): de wachtregels noemden ook geometrie- en tessellatiestappen, die Direct3D 9 niet heeft. Daardoor wachtte het hoekpuntwerk van elke ronde op de pixels van de vorige. Weglaten: 4 tot 6 beelden per seconde erbij op Sky Sanctuary en Shinobi. `SASRT_GEOMETRYWAIT=1` zet het terug voor een vergelijking.
- **Schaduw delen met de buren** (`Look` in `SlSceneOnePass.cpp`): elke pixel leest 4 van de 16 groepen, de vier pixels van een blokje samen alle 16. Liggen ze ver uit elkaar op de schaduwkaart (verte, randen), dan leest elke pixel ze zelf. `SART_SHADOWSHARED=0` uit. Ongeveer 4 beelden per seconde op Billy Hatcher.
- Lichtprogramma met stralen per hoek, een schaduwstraal voor drie kaarten, en een compacter programma voor de donkere hoekjes (`SlSceneOcclusion.cpp`, `SART_OCCLUSION=0` is het origineel).
- De kopie van het beeld voor het water alleen als iets hem leest ('SCN'-berichten); die herkende eerst zijn eigen kopieerstap als lezer.

Wat niet hielp (niet opnieuw proberen): objecten van voor naar achter tekenen (de chip slaat verborgen pixels zelf al over), schaduwkaart in 16 bits, twee kijkrondes in de schaduw (minder uitlezingen maar een groter programma: trager), de uitzonderingen in een lus, de overgang tussen kaarten over de buren verdelen (geen meetbare winst, iets minder zuiver), meer beelden vooruit (`SASRT_AHEAD`), randverzachting of scherpere texturen uitzetten (hooguit 1 beeld).

Grenzen van het toestel: de chip mag 1508 MHz, maar zakt door warmte in de chip naar ongeveer 1274; is de behuizing rond 40 graden, dan houdt het systeem hem op 858. Daar is niets aan veranderd.

### Stand na meten (23 december, ochtend)
- Korte races (45 s, 60-limiet, kabel erin, toestel 33-37 graden): alle twintig banen rond 60 in de race; Shinobi begint op 55.
- **Lang achter elkaar niet**: 16 minuten zware banen (`heat.sh 4 2,1 1,2 2,3 0,0`), aan de kabel en ladend. Na ongeveer 3 minuten is de behuizing rond 40-42 graden en houdt het toestel (POWERHAL) de chip op 858 MHz: dan 40 tot 55 beelden per seconde, een enkele keer 60. Zonder kabel nog niet gemeten. Met de derde ronde hieronder, zelfde banen en begintemperatuur (38 graden): gemiddeld per baan 57,3 / 52,9 / 57,6 / 54,5 tegen 54,0 / 49,4 / 54,2 / 49,2 ervoor (de eerste 25 s van elke baan niet meegeteld); laagste vijf seconden 42. Nog geen vaste 60 dus. Uitkomst samenvatten: `build/heat_sum.py`.

### Derde ronde (23 december): zuiniger voor een warm toestel
Meten op de warme klok: `sh pinned.sh "2,1"` (858 MHz vastgezet, daarna teruggezet), per onderdeel met `SART_LIGHTWAYS=<wegen>` en `ways.py`. Beeld vergelijken op hetzelfde beeld, tegen de volledige berekening per pixel: `sh way_compare.sh 2,1 1,2`. Stroom: `sh watt.sh "2,1" [VAR=...]` (de meter ververst om de 5 s, dus een hele race nodig; binnen een race afwisselen bedriegt, want dan telt het stuk baan mee).

Billy Hatcher (2,1) op 858 MHz: van ongeveer 21,4 naar 19,4 ms per beeld.
- **Schaduw op halve maat** (`BROAD == 3` en `HALF` in `SlSceneOnePass.cpp`): het hele filter een keer per vier pixels, met 1/diepte erbij. De lichtstap leest dat in een keer uit; klopt de diepte niet (randen, verte), dan rekent de pixel zelf. 1,2 tot 1,5 ms sneller dan met de buren delen, en dichter bij de volledige berekening (meer dan 8 stappen af: 0,1 tot 0,4% van de pixels tegen 0,5%). `SART_SHADOWSHARED=2` is de vorige manier, `=0` elke pixel zelf.
- **Kleurstap** (`QUICK` in `SlSceneTonalBloomColourGradingTask.cpp`): een deling in plaats van drie en halve precisie aan het eind; 0,1 ms. `SART_TONEQUICK=0` uit.

Waar de stroom heen gaat (2,1, 60-limiet): ongeveer 7,9 W, en 2,5 W met een heel klein 3D-beeld. Dus ruim 5 W zit in de pixels van de videochip; de processor en het laden (kabel levert 500 mA) zijn het niet.

Wat ook niet hielp: drukke draden op de snelle kernen en de rest op de zuinige (over hele races geen winst; de telefoon zet ze bovendien steeds terug), hints uitzetten, `floatEmulation` anders, de regel om oneindig en nan te bewaren weglaten, mengen uitzetten zonder lampen, minder kijkpunten in de halve schaduw (patroon zichtbaar), vlakken van de zon af overslaan. Donkere hoekjes delen (vier punten per pixel, vier van de buurman; 0,3 ms) is weer verwijderd: de acht punten houden elkaar per pixel in evenwicht, gedeeld wordt het beeld te donker. Met een andere verdeling wijkt na het vervagen nog 5 tot 8% van de pixels meer dan 8 stappen af. Nameten: `SART_SSAODUMP=save` en `ssao_compare.py`; de losse versie is gelijk aan het origineel op een paar pixels na. Alle tussenbeelden zijn al gecomprimeerd (AFBC), texturen zijn ASTC.

Bewust niet gedaan: grover inkleuren (`VK_KHR_fragment_shading_rate`, de chip kan het). Dat kost beeldkwaliteit en is afgewezen.

Ook afgevallen: kleurstap en randverzachting samen (de randverzachting heeft de kleuren van de buren nodig, dus dat wordt duurder), en modellen weglaten (443.000 driehoeken in 1335 stukken; niets dat zonder kans op zichtbaar opduiken weg kan).

Zuiniger laten draaien (23 december, telefoon op de kabel, 24-29 graden accu, `watt.sh` en `clockwatt.sh`, heen en terug gemeten): gewoon 6,7 en 6,4 W; `APerformanceHint_setPreferPowerEfficiency` 7,4 en 7,2 W, dus geen winst en weer weggehaald; buiten het scherm 5,3 en 6,4 W. Klok vast op 1040 MHz (buiten het scherm) scheelde niets duidelijks. De meter schommelt een watt tussen gelijke races. Het scherm gaat in het spel al naar 60 Hz (ook met 144 Hz afgedwongen in de instellingen), de telefoon legt het beeld niet zelf nog eens neer (`composition=DEVICE`) en het spel tekent rechtstreeks in het beeld van het scherm. Daar is dus niets meer te halen.

Wereld en licht in een keer tekenen, en eerst de diepte (23 december, 858 MHz, om en om binnen een race gemeten; niet gebouwd). De chip kan het (`VK_KHR_dynamic_rendering_local_read`, `VK_EXT_shader_tile_image`), maar het wegschrijven van de drie beelden kost maar ongeveer 0,3 ms (gemeten met storeOp DONT_CARE) en het teruglezen 0,1-0,15 ms (beelden van een pixel in het licht). De diepte moet dan apart vooraf, want schaduw en hoekjes hebben die nodig: 0,7-0,8 ms als alles dicht is. Samen dus verlies. Eerst de diepte tekenen binnen dezelfde stap, zodat verborgen vlakken wegvallen: leek 0,6-1,7 ms te schelen, maar alleen doordat bladeren en hekken als dicht telden (fout beeld). Zonder die vlakken in de dieptestap: -0,06, +0,26 en +0,18 ms (2,1, 1,2 en 0,0, mediaan van de wereldstap), dus niets. Met die vlakken en hun gaten: 0,1-1,5 ms trager.

### Startscherm en standen (23 december)
De app opent met `LauncherActivity` (`MenuView` tekent alles zelf, `Letters` de letters van het spel, `Options` de standen en de uitslag van de test, `GameFiles` het kopieren). Plaatjes en letters maakt de app zelf uit de eigen pc-versie (zie "De app om te delen"). `GameActivity` draait in een eigen proces (`:game`) en krijgt de instellingen als "options" mee, dezelfde VAR=waarde als bij het testen; zo gelden ze bij elke start. Afsluiten in het spel komt terug in het startscherm. `menu_shot.sh` en `look.sh` maken plaatjes in de emulator.

Standen: High is precies wat het spel altijd al deed en blijft de standaard. Iedere stand is per instelling aan te passen (gele ster) en terug te zetten. Niets verandert vanzelf; de test adviseert alleen.

Wat elke instelling kost (`sweep.sh`, 858 MHz, ms per beeld, zelfde stuk race; verschil tussen twee gelijke races tot ongeveer 0,3):
| 2,1 | ms | | 2,1 | ms |
|---|---|---|---|---|
| High (100%) | 19,16 | | omgevingsschaduw uit | 17,24 |
| 90% | 16,66 | | omgevingsschaduw 2 / 3 | 26,09 / 40,80 |
| 85% | 15,41 | | randverzachting uit | 19,17 |
| 75% | 12,87 en 13,34 | | textuurfilter uit / 16x | 18,87 / 20,10 |
| 60% | 11,02 | | auto's 0 | 18,16 |
| 50% | 10,14 (processor) | | bewegingsonscherpte aan | 19,20 |
| schaduwen 0 / 1 / 3 | 18,95 / 19,00 / 19,88 | | schaduwranden 2 | 19,36 |

Hele standen op 2,1: Low 9,31 (60%, omgevingsschaduw uit, auto's 0), Medium rond 13,1, High 19,16, Ultra 28,33. Water (1,2): High 20,57 · spiegelend water 21,34 · water 0 / 3: 20,87 / 20,76, dus geen winst.
Dus in Low alleen: kleiner 3D-beeld, omgevingsschaduw uit, auto's 0. Kleinere schaduwen, geen randverzachting en een lager filter leveren vrijwel niets op en blijven daarom staan. Schaduwstand 0 viel eerst terug op de vier losse lichtstappen (23,73 ms); hij heeft nu ook drie zones, in een plaatje van 512 (`SeShadow.cpp`, `SeWindow_Tasks_Create.cpp`). De lichtstap in een keer blijft dus in elke stand aan. `PhoneSceneScale` rondt af op vier pixels, anders kan die stap niet.

Telefoontest: `SASRT_TEST=<bestand>` in `host/app.cpp`. Race 2,1 zonder limiet op High, 8 s wachten vanaf de start (`h_Racing` in `RaceHandler.cpp`), 25 s meten: tijd van de videochip en van de drukste draad. Aparte voortgang (`testsave`). `Options.rate` rekent dat om met de cijfers hierboven; "warm" is 1,4 keer zo lang voor de videochip (gemeten: 13,70 ms met de klok vrij, 19,16 op 858 MHz) en 1,2 voor de processor (schatting). Is de processor de rem, dan staat dat erbij.

Talen: `Words.java` heeft alle teksten van het startscherm in zes talen (`check_words.py` controleert ze, en of elke letter getekend kan worden). Namen van talen staan in de gekozen taal. Keuze 0 volgt de telefoon: "Telefoon (...)" als de taal bestaat, "Automatisch (Engels)" als niet. Het spel krijgt zijn taal als `SART_LANGUAGE` (0 Engels, 1 Frans, 2 Duits, 3 Italiaans, 4 Spaans). Ontbreekt de spraak (`StreamsFra/Ger/Ita/Spa.pck`), dan is de spraak Engels en zijn de teksten in de gekozen taal.

Waar instellingen vandaan komen: van de pc-versie zelf schaduwen, omgevingsschaduw, gladde randen, bewegingsonscherpte, auto's en taal; van Re-Transformed de hogere trappen daarvan, beelden per seconde, textuurfilter, schaduwranden, spiegelend water en werkende water- en textuurstanden; van deze port de 3D-resolutie in procenten, de vier standen en de telefoontest.

Crash van de geluidsspeler hersteld: startte een geluid dat niets te spelen had, en werd datzelfde object binnen dezelfde 10 ms gestopt, dan werd opgeruimd geheugen gelezen (`StopWhere` in `sound_engine.h`). `cut_test.sh` speelt het na met de geheugencontrole aan: 5133 keer starten en meteen stoppen, zonder fout.

Instellingen: alleen de pijltjes veranderen iets; tikken op de rest van een rij (of kiezen met een pad) toont de uitleg. Boven de lijst twee knoppen, opgelicht als de stand zo staat. "Reset naar standaard" zet de stand terug zoals hij hoort. "Reset naar geoptimaliseerd" doet dat ook, maar met de scherpste resolutie (nooit hoger dan die van de stand zelf) die volgens de telefoontest ook warm vloeiend blijft (`Options.optimize`); zonder test vraagt hij eerst om de test. Bij de testuitslag 13,7/8,5 ms: Hoog 85%, Ultra 70%, Laag en Gemiddeld onveranderd. Resoluties worden uit het scherm van het toestel berekend, afgerond op vier zoals het spel dat doet.

Geluid van het startscherm: `Sound.java` -> `Java_nl_sasrt_Sound_*` onderin `host/sound.cpp`, dezelfde geluidsmotor in het proces van het startscherm. Gebeurtenis `Play_00_FE`, schakelaar `FE_Music`: `MainMenu` op Start en Test, `Options` op Settings en Bestanden en zolang de spelbestanden er niet zijn, `Loading` alleen tijdens het kopieren: daar de hele laadmuziek (gebeurtenis `Play_Loading`/`Stop_Loading`, golf 918020351, 13,7 s, herhaalt zonder gat; het pc-spel speelt zelf alleen het eerste kwart ervan, 606011469, en de gokkastmuziek `FruitMachine` bij het laden van een baan); wisselen als `PlayFEMusic` in het spel. Het geluid zit in de app zelf: `menu_music.py` maakt uit de eigen pc-versie kleine pakketten met alleen deze muziek en geluidjes (10 MB, `build/music` -> `assets/own/music`), de app pakt ze per versie een keer uit naar `files/music`. Nagemeten: precies hetzelfde geluid als met de volledige pakketten. Geluidjes als in `cOptions` en `cPopupHelper` (Navigate, Select, Back, Small_Pane, Blue_Box). Muziek en effecten op 75, zoals het spel ze zelf eerst zet. Weg uit beeld: vervagen en de draad stopt. `SASRT_SOUND=null` of `file` (menu.raw) in options.txt geldt ook hier.

Icoon van de oude app (de app om te delen heeft een eigen, getekend icoon): `app_icon.py` haalt het uit de .ipa (`iTunesArtwork`, 600x600; anders AppIcon76x76@2x, 152x152). Zelfde plaatje als de Android-versie, die hoogstens 192x192 heeft.

### Water (fout in de overzetting, hersteld)
Een pointer naar een lidfunctie is hier 8 bytes en op Windows 4. In vier waterstructuren stond er daarna opvulling, waardoor alle gegevens verschoven gelezen werden: golven, peil, spetters. Afterburner toonde zelfs draadwerk. Op Android vervalt die opvulling; `ClassWaterCallback.h` bewaakt de maat. Ook wacht de waterdiepte nu op de waterkleur (`SASRT_WATERWAIT=0` uit).

### Donkere hoekjes uit
`SART_AMBIENTOCCLUSION=0` gaf een crash bij het opstarten, omdat de lichtstap een plaatje pakte dat er dan niet is. Hersteld.

### Taxi: spiegeling en wissel van camera (23 december)
- De witte vlakken met harde trapranden op motorkap en kofferbak horen zo: het spel spiegelt een vast plaatje van een stad (`city_ref2_diff`, 128x128, gebouwen als silhouet) in de lak, alleen waar geen schaduw valt. Vergeleken met een opname van de pc-versie op dezelfde baan met dezelfde taxi: zelfde vlakken. Ook de korte flits waarin de motorkap oranje is (kort na "GET READY") zit in de pc-versie.
- Wel een fout, hersteld: bij de wissel van camera (naar "3") was een beeld lang de oude camera nog te zien, al half opgelicht. `EmSumoToolNode::FadeScreen` begon te tellen vanaf het laatst getoonde beeld in plaats van vanaf zijn eigen tik. Nu begint een overgang op zijn tik (`SumoToolFader_Behind`): gemeten 255 (zwart) in plaats van 195 op dat beeld.
- Donkere ruitjes op de kofferbak die tijdens het rijden aan en uit springen (vermoedelijk de schaduw van de antenne, dunner dan een punt van het schaduwplaatje): zit ook in de pc-versie. Geteld op het donkere stuk voor de poort, deel van de beelden met ruitjes: pc-opname 18% (ronde 1) en 30 tot 43% (ronde 3), telefoon 33%, emulator 28% (breed), 36% (16:9 met `SART_SHADOWQUALITY=0`, de stand van het origineel) en 41% (16:9). Een breder beeld geeft iets grotere ruitjes, niet vaker. `SART_SHADOWLEVEL=3` lost het niet op: ruitjes half zo groot, maar in 53% van de beelden. Zo gelaten.

### Bekend verschil
Op etalageruiten die precies evenwijdig aan de zon staan (Dream Valley) toont ook het origineel schaduwruis; bij ons heeft die een ander patroon.

### App
Er is een echte apk (`build_apk.py install`). Voortgang wordt in de app bewaard. Terug-knop: terug in het spel; de app verlaten zet een race op pauze. Een gamepad werkt ook als hij later wordt aangesloten: de eerste is speler 1, samen met aanraken. De plaatjes van de knoppen maakt de app op de telefoon uit de eigen iOS-kopie. Taal: Engels, Nederlands zit niet in het spel. De gewone Time Attack houdt het scherm van de pc, want iOS heeft die stand niet; die van World Tour is wel omgezet.

Gedeeld scherm met twee en vier spelers is in de emulator bekeken en gebruikt waar nodig de vier lichtstappen van het origineel.

## Bouwen en delen
`python build.py --ipa <bestand.ipa> --pc <map van de pc-versie>` bouwt alles; allebei zijn verplicht (`paths.py` controleert ze, `paths.json` onthoudt ze). `python make_source.py` maakt `build/share/android-port`: alleen broncode, met de wijzigingen aan Re-Transformed en DXVK als patches, en controleert dat er geen spelbestanden of eigen namen in staan.

### De app om te delen (`nl.sasrt.app`, 23 december 2026)
Keuze van de gebruiker: een app zonder iets van SEGA, die op de telefoon zelf uit de eigen .ipa en pc-versie de mooie versie maakt. Staat naast de oude `nl.sasrt.port` op de telefoon van de gebruiker (die blijft zoals hij is; `look.sh`, `phone_app.sh`, `tap.sh` en dergelijke horen daar nog bij).
- **Aanleveren**: map, .zip (ook Deflate64), .rar, .7z, .tar(.gz/.xz), .ipa, ook in elkaar (`Supply.java`, `Archive.java`, `host/archive.cpp` met de leesdelen van libarchive en liblzma). De app zoekt zelf uit wat het is, in welk vak het ook gekozen wordt.
- **Controle** (`GameFiles.look`): alle bestanden er, lengte volgens de inhoudslijsten, en het juiste .exe (`Image.fits`). Bij .7z en .rar kan dat vooraf alleen op naam: alles zit achter elkaar geperst, dus kijken betekent helemaal uitpakken. Daar gebeurt het tijdens het kopieren (`checked`), in een keer door het archief heen, in de volgorde van het archief zelf.
- **Omzetten** (`Art.java`, `host/art.cpp`): plaatjes, letters en touchknoppen, eerst, zodat het scherm na een seconde of tien mooi wordt. `menu_art.py` en `touch_ios.py` maken op de pc hetzelfde, om mee te vergelijken. Verandert er iets aan wat gemaakt wordt: `Art.VERSION` ophogen, dan maakt de app het na een update een keer opnieuw uit de bestanden die er al staan.
- **Echte onderdelen, onveranderd** (`Parts.java`; laatste keuze van de gebruiker op 23-12-2026, ook na een getekende en een bijgekleurde versie): vensters, knoppen, tabs, pijltjes, waardevakken en balken zijn de losse stukjes van het spel, zonder eigen kleuren of laagjes. Nagemeten in het spel: venster 60% dekkend (153), strepen op 36% (92), regels smal (48 van 720 hoog) met de tekst in hoofdletters precies in het midden, het waardevak bijna zo hoog als de regel, de gekozen regel donkerblauw met gloeirand. Op de hoge knoppen staat tekst onder de glans. Ter vergelijking: `build/ref_audio.png`, `ref_options.png`, `ref_popup.png`, `ref_main.png`.
- **Beginpagina** (keuze van de gebruiker, 23-12-2026): geen venster met de stand meer; het logo staat in het midden en draait een keer binnen als de app opengaat, beeld voor beeld overgenomen van het titelscherm van het spel (`SPIN` in `MenuView`). De stand staat in de regel onderin. Tabs: SPELEN, INSTELLINGEN, BESTANDEN, UPDATES (altijd; kijkt bij een tik; een ster erbij als er een nieuwe is). De telefoontest zit bij Instellingen, rechtsboven.
- **Tekst bij een release**: zet op GitHub een stuk per taal onder een kop met de naam van de taal (`## English`, `## Nederlands`, `## Deutsch` ...). De app laat het stuk in de gekozen taal zien, anders het Engelse, anders alles (`Updater.notes`). Voorbeeld: `build/release/tekst.md`. Zonder koppen kan ook. Na 220 tekens kapt hij af.
- **Eigen app met het echte icoon** (wens van de gebruiker, 23-12-2026; geen snelkoppeling): Android laat een app zijn icoon niet wijzigen. Daarom maakt de gedeelde app (`nl.sasrt.app`, vlag) bij "Begin met kopieren" op de telefoon een kopie van zichzelf (`nl.sasrt.mijn`, "Sonic Racing") met het icoon uit de .ipa van de speler (`iTunesArtwork`), ondertekend met een sleutel van die telefoon, en laat Android die installeren. Die kopie krijgt toegang tot wat gekozen was, kopieert zelf en haalt daarna de gedeelde app weg. Voor het installeren maakt de gedeelde app alles klaar wat het kopieerscherm nodig heeft (`GameFiles.prepare`, `Ready.java`, `Sounds.java`): plaatjes en letters uit Frontend, en kleine geluidspakketten van samen zo'n 15 MB (vijf banken, elf muziekstukken, de codeboeken). De kopie haalt dat bij de allereerste start als een bestand op bij `OwnKey` (0,2 tot 0,3 s) en opent dus meteen in de stijl van het spel, met de laadmuziek. Klaarzetten duurt in de emulator zo'n 4 s uit een map en 15 s uit een .zip. Uit een .7z of .rar gebeurt het niet: die moet van voor naar achter uitgepakt worden, dat zou net zo lang duren als het kopieren zelf; dan maakt de kopie het zelf tijdens het kopieren, zoals eerst. De kopie moet met `CATEGORY_LAUNCHER` gestart worden, anders opent het icoon tijdens het kopieren een tweede scherm. Zonder keuzes (wens van de gebruiker): `own()` gaat meteen naar het schuifje van Android; na het kopieren zegt `sendAway()` met alleen een OK-knop dat de oude app weggaat, en dan komt Androids eigen bevestiging (die kan een gewone app niet overslaan; bij annuleren opnieuw bij de volgende start). Gaat er iets mis, dan staat het onder Bestanden boven de knop om opnieuw te beginnen. `Own.java` (geheel), `ApkMaker.java` (zip + ondertekening v2), `OwnKey.java` (geeft de sleutel alleen aan de kopie), `AppIcon.java`. Het manifest van de kopie wordt bij het bouwen gemaakt (`assets/own_manifest.bin`).
- **Updates van de kopie**: dezelfde release-apk; de kopie controleert zelf of die van de maker is (`nl.sasrt.maker` = sha256 van het certificaat van `release-key`), maakt er weer een kopie van met het icoon dat hij heeft, en laat Android die installeren. Getest: 1.0 -> 1.1, en een anders ondertekende 1.2 wordt geweigerd. Raakt `release-key` kwijt, dan komen ook deze updates niet meer aan.
- `build/fresh.sh`: in de emulator van niets tot de vraag over de eigen app.
- **Eerst op de schijf, dan pas het merkteken** (`GameFiles.settle`): viel de telefoon uit vlak na de eerste start, dan stond `game.macho` er met 0 bytes en ging het spel nooit meer open. Uitgepakte en gekopieerde bestanden worden nu eerst echt weggeschreven, en een leeg `game.macho` wordt opnieuw gemaakt.
- **SEGA in de broncode**: Re-Transformed bevat kant-en-klare shaders en tabellen die letterlijk in het .exe staan (845.475 bytes). `take_out.py` haalt die uit `game.macho`; de app zet ze terug uit het .exe van de speler (`Image.java`, met controlegetal). Het moet dus dezelfde Steam-versie zijn als die van de bouwer.
- **Updaten** (`Updater.java`): kijkt bij het openen naar de laatste release van de repository in `release.json` (leeg = nooit), vergelijkt versie, controlegetal (sha256 van GitHub), pakketnaam en sleutel, en laat Android installeren. `update_test.py` speelt GitHub na voor een testversie (`SASRT_VERSION`, `SASRT_UPDATES`); zo'n testversie nooit uitgeven.
- **Sleutel**: `../release-key`. Kwijt = niemand kan nog updaten; uitgelekt = een ander kan updates namaken.

Getest in de emulator (AVD `sasrt_big`, 48 GB): eerste start met zip + .ipa, met map + .ipa en met .7z + .ipa in een map, alle bestanden daarna gelijk aan de pc-versie; verkeerd bestand, .ipa in het pc-vak, archief met verkeerd .exe; update met goed en fout controlegetal (voortgang, instellingen, plaatjes en bestanden onveranderd); zonder internet.
Het bronpakket is ook los gebouwd, vanaf nul (8 minuten). `check_apk.py` weigert ook testversies en de gebruikersnaam van de pc (die stond eerst via mappaden in `libsasrt.so`; nu `-ffile-prefix-map`).
Filmpjes (`logos`, `drifting` na een minuut op het titelscherm, `credits`, `gameclear`): alle vier in beeld gezien in de nieuwe app, `gameclear` op de plek van `logos`; geluid daarbij niet beluisterd. Kies je de pc-versie opnieuw, dan wordt alleen gekopieerd wat mist.
Niet getest: een echte .rar van het spel (wel het lezen van .rar-voorbeelden, en het afkeuren ervan in de app) en een update vanaf GitHub zelf.

## Geluid
Banken van Wwise versie 72; `pck_look.py` en `bnk_look.py` lezen ze volledig (alle 15.000 objecten precies op maat). Codecs: ADPCM (0002) en Vorbis met losse codeboeken (ffff).

### Gokkast en diskette tijdens het kopieren (2026-12-23)
`SlotMachine.java` is de gokkast van het laadscherm (scene `FRUIT_MACHINE` in `fruitmachine_en`), alleen te zien zolang `menu.copying` gezet is. Plekken, rolvolgorde (3 x 20 plaatjes) en het nastuiteren komen uit die scene; duur van de rollen (1,1 / 1,7 / 2,4 s, of 3,4 s als de eerste twee gelijk zijn) en de winstkans (1 op 4, plus toeval) zijn zelf gekozen. Gratis, geen prijzen, raakt de voortgang niet. Geluiden: `Play_HUD_Coin`, `Play_HUD_Fruitmachine_Spin` (een lus: moet met `Stop_...` uit), `_stop01..03`, `_Win`, `_Lose`.
Het laadicoon is de opslaananimatie van het spel (`SAVING_ICON\SAVING_GROUP` in `commonprojects_en`: ring, diskette die verdwijnt en terugkomt, ster rondom in 80 beelden). Keuze van de gebruiker: die met de diskette, niet de ring met ster van `FRUIT_MACHINE_LOADING_ICON`.
Kopieren: `GameFiles` zoekt eerst alles op en telt de voortgang over alle bestanden samen; te weinig ruimte wordt vooraf gemeld. Is het kopieren klaar terwijl de rollen draaien, dan mag die beurt af (`busy()`), en daarna worden aanrakingen 0,8 s genegeerd (`rest()`): anders startte een tik voor de gokkast de telefoontest.
De eerste start naspelen kan met `build/startdemo.sh [taal]` in de emulator (na `emu_app.sh`; opruimen met `undemo.sh`).
Tijdens het kiezen van de map (een scherm van Android, onze activiteit is dan gestopt) speelt de muziek door: `LauncherActivity.watch()` kijkt elke 0,25 s of onze taak nog zichtbaar is (`isVisible=true` in de tekst van `TaskInfo`; een gewone functie ervoor is er niet) en zet het geluid anders uit. Ontbreekt die tekst ooit, dan is het daar gewoon stil. Bij terugkomst opent `start` een nieuwe geluidsstroom (Android 17 kan geluid van achter een ander scherm dempen; op de telefoon niet nagekeken).

### Credits en save in de launcher (2026-12-23)
- **Credits**: knop rechtsboven op het beginscherm. Eerst JustMLC (Android) en Tyaap (Re-Transformed), dan de lijst van de pc-versie als gewone tekst (`app/assets/credits.txt`: `>` voor een kopje, tab tussen twee kolommen), overgenomen uit `credits.usm`. Tempo, regelafstand en kleuren zijn in dat filmpje gemeten: 120 px/s en 31,46 px bij 720 hoog. Vegen kan altijd; drie seconden na de laatste aanraking rolt de lijst verder. De iOS-app heeft ook een sleepbare lijst, maar met het kortere mobiele team en zonder vanzelf rollen. `check_words.py` kijkt of het lettertype alle tekens heeft.
- **Schuifbalk**: het spel (`mainfe`, `commonprojects`) tekent hem altijd op ware grootte, 32 x 451 bij 720 hoog, met een knopje van 20 x 40 dat van 40 tot 372 onder de bovenkant schuift; niets rekt uit. De launcher doet dat nu ook; bij Instellingen is het geheel iets kleiner, omdat de lijst lager is.
- **Save** (`SaveFile.java`): `ast_save.bin`, altijd 600064 bytes, dezelfde vorm als op de pc (Steam: `userdata/<nummer>/212480/remote`). Kop van vier getallen: som, versie 2, som van de gegevens, lengte. Inladen controleert lengte, versie en som, sluit eerst een spel dat nog openstaat, en bewaart de vervangen save als `save_before.bin`; terugzetten wisselt de twee om. Exporteren leest het bestand na het schrijven terug.
- Getest in de emulator: geen save, beschadigde save, inladen, vervangen, terugzetten, exporteren (md5 gelijk), inladen met het spel open, en een pc-save in het spel zelf (licentie en sterren kloppen).

### Altijd liggend, ook op een tablet (2026-12-23)
- Telefoon: `sensorLandscape`; Android draait het scherm. Gefilmd in de emulator: na zwart meteen liggend, launcher en spel, beide apps.
- Groot scherm (kleinste breedte vanaf 600 dp: tablet, uitgeklapte vouwtelefoon): Android negeert die vraag (`ignoreOrientationRequest`) en zou de app klein in het midden zetten. `Lying.java` vraagt daar `FULL_SENSOR`, en de app draait zijn beeld zelf een kwartslag als het scherm rechtop staat. Launcher: `MenuView` draait het canvas en de aanraking. Spel: DXVK (`dxvk_presenter.cpp`) geeft bij een rechtop oppervlak `preTransform = ROTATE_270` met breedte en hoogte verwisseld; Android draait dan bij het samenstellen, zonder extra stap. `SurfaceControl.setGeometry` (scheef) en `TextureView` (soms een half beeld) deugden niet.
- Op schermen smaller dan 16:9 schaalt de launcher op de breedte (1280) in plaats van de hoogte.
- Getest op 1200x1920 en 1536x2048, met draaien terwijl het spel loopt. Niet op een echte tablet.
- De save-knoppen staan alleen in de eigen app: wat in de deelbare app wordt ingeladen gaat niet mee over.

### Geschiedenis in git
Drie mappen met elk hun eigen geschiedenis, alleen op deze pc: `android-port` (branch `main`), `Re-Transformed` (branch `android`, bovenop de oorspronkelijke `enhanced`) en `third_party/dxvk` (branch `main`: eerst DXVK zoals opgehaald, dan onze wijzigingen). Na elke afgeronde wijziging vastleggen, in elke map waar iets veranderd is. Sleutels, spelbestanden, gebouwde bestanden en `paths.json` staan in `.gitignore`. `make_source.py` vergelijkt Re-Transformed met `origin/enhanced`, dus vastleggen verandert het bronpakket niet.
