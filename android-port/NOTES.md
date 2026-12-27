# Transformed Mobile: technische notities

Wat gemeten is, waarom dingen zijn zoals ze zijn, en wat al geprobeerd is. Hoe de onderdelen samenhangen staat in de `README.md` van `host`, `guest` en `app`; bouwen, uitgeven en testgereedschap in `BUILDING.md`.

## Vaste regels
- **Basis: [Re-Transformed](https://github.com/Tyaap/Re-Transformed) van Tyaap**, tak `enhanced`, nu commit `7463f7cd9d6b24d603b742ef6842dba4ba248c7e` (25 december 2026). Komt er een update van Re-Transformed mee, dan noemt de commit altijd: Tyaap, de link, en de commit waar we dan op zitten. Hetzelfde geldt voor de momentopname op GitHub.
- Uit Re-Transformed gaat **niets van derden** mee: geen FSR, DLSS, XeSS, Reflex of Anti-Lag 2 (daarop is de toestemming gegeven).
- Spelbestanden, en wat de app er op het apparaat van maakt, komen nooit in git, in de app of in het bronpakket. `check_apk.py` en `make_source.py` bewaken dat.
- Zo dicht mogelijk bij het origineel: meten in het spel of het iOS-programma en dat overnemen, niets zelf erbij verzinnen.
- Beeldkwaliteit gaat nooit stilletjes omlaag. High is altijd volledige resolutie.
- Elke afgeronde wijziging apart vastleggen, in elke map waar iets veranderd is. Lokaal zijn dat drie geschiedenissen: `android-port` (`main`), `Re-Transformed` (`android`, bovenop `enhanced`) en `third_party/dxvk` (`main`).

## Aanpak
- De spelcode wordt gebouwd als echte ARM64-code met 32-bits pointers (`arm64_32`). Daardoor kloppen alle structuren met de spelbestanden zonder die om te zetten.
- Het resultaat is `build/game.macho`. De lader (`host`) zet dat onder de 4 GB in het Android-proces.
- Direct3D 9 gaat via DXVK 3.2.1 naar Vulkan, met een eigen vensterlaag (`host/dxvk/wsi_android.cpp`).
- DXVK eist van een videochip meer dan dit spel gebruikt. Mist hij iets, dan stopt het spel binnen een seconde na de startknop, en `run.log` zegt `Missing:`. Tot en met 1.2 gebeurde dat op de Adreno 740 en 720 (gehele getallen van 64 bits) en op oudere Mali's zoals de G715 en G610 (dat, en `dualSrcBlend` en `depthClipEnable`). De Adreno 740 is gezien in een log van een speler, de rest staat zo op vulkan.gpuinfo.org. Die eisen zijn eraf (`ANDROID_OPTIONAL` in `dxvk_device_info.cpp`). `SASRT_FEWFEATURES=1` doet zo'n chip na in de emulator; met 1.3 start het spel op de Adreno 740 (log van een speler).
- De Mali-G52 (goedkope toestellen, zoals een Moto G05 met Helio G81) mist nog twee dingen; tot en met 1.4 stopte het spel daar meteen (log van een speler). `depthClamp`: het spel vraagt altijd om afsnijden, dus vastzetten is niet nodig. `descriptorIndexing`: DXVK heeft een tabel met alle samplers en schrijft erin terwijl de chip hem leest. Tot en met 1.6 kreeg zo'n chip een tabel van een vaste maat (128). Vier spelers met een G52 (driver 49.1): het spel start, maar de driver weigert alle fragmentprogramma's die een texture lezen (`VK_ERROR_INITIALIZATION_FAILED`) en neemt de andere; het beeld blijft vrijwel zwart. 1.6 zette er `SampledImageArrayDynamicIndexing` bij, wat Vulkan voor zo'n tabel eist: ook geweigerd. Arms eigen vertaler (Mali Offline Compiler, driver r51) weigert die mogelijkheid voor een G52, al zegt de driver zelf dat hij haar heeft. Nu is er geen tabel meer: elke sampler krijgt een vaste plek (`host/dxvk/vk_sampler_table.cpp`), naar waar zijn nummer in de push data staat, met een set voor elke combinatie die het spel gebruikt; ook staan er geen getallen van 8 of 16 bits meer in de push data. Nagekeken met `SASRT_FEWFEATURES=2`: hetzelfde beeld, elke sampler op zijn plek, en Arms vertaler neemt alle 424 programma's van een race en alle 916 met een texture van het hele spel. Niet zeker: 1.5 had die mogelijkheid niet en werd op de telefoon ook geweigerd, terwijl r51 die vorm neemt; 49.1 is dus strenger, en alleen een speler met een G52 kan zeggen of dit genoeg is. Een speler met een Infinix Smart 20 bevestigt op 27 december 2026 dat het werkt. Zo vraag je het de vertaler: `malioc --vulkan --spirv -c Mali-G52 --fragment -n main <programma.spv>`, met het programma zoals de driver het krijgt (dat van `DXVK_SHADER_DUMP_PATH` heeft nog andere setnummers). De controlelaag van Vulkan in de emulator merkt ontbrekende functies niet op en bewijst hier niets. Bevestigd op een Redmi 12 (Helio G88, driver 49.1.0) met 1.10: het beeld klopt. Maar het is traag: op de laagste stand (50%) 21 tot 30 beelden per seconde in de menu's en rond de 9 in een race. De videochip remt: de device test (High) gaf 1075 ms per beeld, de drukste thread 502 ms.
- Gemeten op een Redmi 12 (Mali-G52 MC2, logs van dezelfde speler): het licht in één stap (1.11) brengt de device test van 1075 naar 418 ms per beeld, en races op de laagste instellingen van ongeveer 9 naar 12 beelden per seconde (andere banen). De videochip blijft de rem: 78 van de 78 ms, de drukste thread 37.
- **De device test meet sinds 1.12 ook elke tekenronde** (`device_test.cpp`, `SasrtMeasurePasses` in DXVK): na de uitslag, die dan al bewaard is, nog zo'n 4 s, minstens 4 beelden. In de log: `PASSTIMES frame …` en per ronde een regel `PASS`, in volgorde: tijd per beeld, hoe vaak, maat, formaten, laatste pixelprogramma. Tot en met 1.12 op stand High, daarna op de hoogste stand die de test haalde. Wacht de videochip op de processor, dan telt dat wachten bij de rondes mee: eerst de regels `the test: …` lezen.
- **Sinds 1.13 tekent de test elke stand echt** in plaats van alleen High. De race rijdt op Very low (minste geheugen). Op vaste plekken in de race staat de wereld stil en komt hetzelfde beeld in elke stand langs, van laag naar hoog, tot er een te traag is; die en alles erboven vervalt. Zo verschilt alleen de stand. Stilstaan kost het spel geen rekenwerk, dus dat wordt onderweg gemeten en erbij geteld (`Processor`). De uitslag wordt na elke stand bewaard: loopt het spel vast, dan staat er `trying=<stand>` en raadt de app die stand en hoger niet aan. Texturen en auto's blijven die van Very low, want die kiest het spel bij het laden; dat verschil rekent `FrameRates` erbij. `h_TestNewLevel` neemt de instellingen midden in de race over: `PcGameSettings_ApplyPictureAgain` en `SeWindow::PhoneSettingsAgain`.
  Zonder beeldgrens (`SART_FRAMECAP=0`), anders krijgt Android te horen dat 60 genoeg is. En zonder op het scherm te wachten: terwijl de wereld stilstaat, gaat maar elke 100 ms een beeld naar het scherm (`SasrtShowEvery` in DXVK), de andere worden alleen getekend. Eerst kwamen Very low en Low op de Edge 70 Pro allebei op 6,9 ms uit, het tempo van het 144Hz-scherm (ook met `SART_VSYNC=0`); nu 2,7 en 5,1. Een 60Hz-toestel zou na Very low al zijn gestopt. De processor heeft met de auto's en de baan van Low 20% en van High 40% meer nodig dan met die van de test (vier tests op hetzelfde toestel); `FrameRates.MODELS_CPU` rekent dat erbij. Een stand die op de eerste plek te traag lijkt, wordt eerst nog een keer gemeten. Texturen, het filter ervan en de auto's blijven die van Very low; de app rekent dat verschil erbij. Hangt de videochip, dan stopt de test (`keepHang`) en blijft `trying=` staan: die stand en hoger heten dan te zwaar. De uitslag gaat eerst naar `newtest.txt`, zodat de vorige blijft als een test wordt afgebroken.
- **Met schaduw uit moet de lijst van zichtbare dingen toch leeg** (`SlScenePSSMTask.cpp`, `SetCullMatrix(0)`): anders tekent het spel bij een stilstaande camera alles dubbel en wacht het bij water voor altijd.
- **Te oud stuurprogramma** (`VideoDriver.java`, `vulkan_version.cpp`): zonder Vulkan 1.3 meldt de app dat bij het openen en sluit hij met OK. Zegt Android zelf 1.3, dan wordt het stuurprogramma niet geladen. Vraag het altijd met `apiVersion` 1.3: de emulator laat anders geen videochip zien.
- **Heet voor de test** is de hittestand van Android of een batterij vanaf 42 graden: niet elk apparaat meldt die stand.
- PowerVR BXM-8-256 (Redmi Note 14 5G, driver 1.615.2347): strookjes van het beeld op een zwart scherm, terwijl de log niets meldt (video van een speler, 1.9). Vermoedelijke oorzaak: DXVK vraagt vensterbeelden met twee kleurformaten (`VK_KHR_swapchain_mutable_format`), en Android vraagt het geheugen daarvoor aan zonder dat erbij te zeggen (`swapchain.cpp`: `GetSwapchainGrallocUsage*` krijgt alleen het eerste formaat), zodat driver en scherm het anders inpakken. Sinds 1.11 krijgen ze op PowerVR één formaat (`dxvk_presenter.cpp`); proberen met `SASRT_ONEFORMAT=1`. Volgens die speler is het beeld sindsdien goed en loopt het spel soepel.
- Samsungs Xclipse (530, 540, 920 en 940: Galaxy A55, S22 en S24 met een Exynos) biedt 128 bytes push data. DXVK eiste er 256, dus tot en met 1.5 stopte het spel daar meteen (log van een speler: `Skipping: Device does not support 256 of push data`). Het spel gebruikt er hooguit 40, zolang pijplijnen heel gemaakt worden; pijplijnen uit delen staan daar daarom uit. `SASRT_FEWFEATURES=3` doet zo'n chip na. Volgens vulkan.gpuinfo.org hebben ze de rest wel. Een speler met een Galaxy A55 bevestigt: 1.6 start daar en loopt vlot. Op een Galaxy A57 (Xclipse 550) zijn met 1.8 het titelscherm en het hoofdmenu wit, behalve het platte beeld en soms de lucht (melding #12). De driver is precies die van de A55 (25.3.21). Het verschil dat DXVK merkt: 256 bytes push data, en daardoor pijplijnen uit delen, wat geen enkel toestel hiervoor deed; en `VK_KHR_shader_float_controls2`, `maintenance5`, `maintenance6`, `load_store_op_none` en `dynamic_rendering_local_read` (vulkan.gpuinfo.org, rapport 53544 en 54169). Op elke Xclipse staat dat nu uit, zodat een 550 getekend wordt zoals een 530. Welke van de zes het is, is niet bekend. De speler met de A57 bevestigt dat 1.9 daar werkt.
- Mali-drivers van versie 36 tot en met 41 lezen de afstand tussen de punten van een model verkeerd als die pas bij het tekenen wordt opgegeven (bevestigd door Arm: https://community.arm.com/support-forums/f/graphics-gaming-and-vr-forum/54241). Op een Galaxy A35 (Mali-G68, driver 38.1) vielen daardoor waarschijnlijk alle 3D-modellen uiteen in losse driehoeken, terwijl het platte beeld klopte. Die drivers krijgen de afstand nu vast in het tekenprogramma (`strideAtDraw` in `vk_compat.h`); `SASRT_FEWFEATURES=1` doet dat ook. Op zo'n toestel zelf nog niet gezien.
- Loopt de videochip vast (`GPU likely hung` in de log; het beeld blijft staan), dan houdt de volgende start bij wat de chip te tekenen krijgt en zet bij een nieuwe vastloper in de log waar hij bleef: `The chip did not get past this`, met de programma's van die stap (`dxvk_hang.cpp`, `cache/dxvk/hung.txt`). Gezien op een toestel met een beeld van 3088x1440 (Adreno 740, driver 0.676.1) bij de eerste 3D-scene, achter de rechtentekst; volgens de log van 1.6 in het eerste vak van de schaduwkaart (`BeginRendering (1024x1024)`). Dat is de eerste stap waarin DXVK drie dingen tegelijk doet die het alleen op telefoonchips doet: een los tekenboek per stap (secondary command buffer), alleen het vlak waarin getekend is, en een kleurdoel dat niet ingeladen wordt. Na een vastloper tekent het spel daarom vanaf de volgende start zoals op een pc, tot er een andere driver is (`drawsPlainly`, `cache/dxvk/draws_plainly.txt`); dat helpt dit toestel niet: met 1.7 loopt het zo in dezelfde stap vast (`BeginRendering (2048x2048)`, drie keer tekenen met twee heel eenvoudige programma's). Het kopiëren van later werk was toen al begonnen. Nadoen in de emulator: `DXVK_CONFIG=dxvk.tilerMode=True`. Loopt een chip vast terwijl er al zo getekend wordt, dan is de volgende start voorzichtig (`careful` in `vk_compat.h`, in de log `Careful`): elke stap wacht op alles ervoor, diepte in D32 in plaats van D24, kopiëren in dezelfde rij als tekenen, en zonder wat `SASRT_FEWFEATURES=1` weglaat. Een Adreno 740 met een oude melding begint daar meteen mee. `SASRT_CAREFUL=1` en `=0` zetten het op elk toestel aan en uit. Of dit helpt, is op zo'n toestel nog niet gezien. Een andere Adreno 740 (driver 0.676.69) kwam daar met 1.3 wel voorbij, op het niveau met 60% resolutie en zonder ambient occlusion. `SASRT_HANG=<seconden>` doet een vastloper na.
- Een tweede toestel loopt ergens anders vast: een POCO F7 Pro (Adreno 750, driver 0.762.49, 3200x1440) al bij het allereerste werk, met zwart beeld en 0 beelden. `dxvk.tilerMode=False` en `SASRT_FEWFEATURES=1` maken daar volgens de speler niets uit, dus tekenen zoals op een pc helpt die telefoon niet. Zelfs het eerste merkteken (vóór een stap van 1x1, waar het spel mee begint) werd niet bereikt: het gaat mis in wat daarvóór komt, het leegmaken van nieuwe plaatjes en buffers. Daarom staan er nu ook merktekens bij die stappen, met soort en maat van elk nieuw plaatje, en noemt de log apart waar het kopiëren, het leegmaken en het tekenen bleven. Welke stap het is, moet een nieuwe log van zo'n toestel zeggen.
- Een Galaxy Z Flip5 (Adreno 740, beeld 2640x1080) start sinds 1.3, maar tekent het titelscherm kapot: de eilanden zijn overbelicht en vol gekleurde ruis, met kaarsrechte grenzen op beeldregel 288 en 576, dus per tegel van de chip. Lucht en menu zijn goed. In de goede strook zien de eilanden eruit alsof het tweede beeld van de g-buffer (de kleur) zwart is. Nagebootst op de pc is het niet: `SASRT_REFUSE=1 DXVK_CONFIG=dxvk.tilerMode=True` geeft een goed beeld, en de controle van Vulkan vindt er niets dat dit verklaart (`validate_sync` en `validate_core`). Ook niet de oorzaak: het licht in een stap van 1.3 (het titelscherm heeft meer zonnen en ging altijd al in vier stappen) en ons eigen wissen van de g-buffer (gebeurt daar niet). Na de vastloper hierboven is dit de tweede fout op een Adreno 740 in wat DXVK alleen voor telefoonchips doet. In 1.8 en 1.9 tekende elke Adreno 740 daarom vanaf de eerste start zoals op een pc, en met de wachtregels van DXVK zelf. `SASRT_PLAIN=1` en `=0` zetten het op elk toestel aan en uit. Dat helpt dit toestel niet genoeg (video en log van dezelfde speler met 1.8, driver 0.676.1, in de device test): vlakke schermen halen 50 tot 86 beelden per seconde, een 3D-scene ongeveer één, en na ruim een minuut loopt de chip vast. Het beeld is per tegel van 672x288 kapot: in sommige tegels zijn de plaatjes op de modellen gekleurde ruis (de bomen, de sneeuw, een strook op de auto) terwijl de rest van die tegel klopt, een stuk is zwart, en een bovenste rij tegels toont een ander moment dan de rest. Dat past bij een chip die midden in een beeld blijft steken en de overige tegels niet afmaakt. Dezelfde driver als bij de vastloper hierboven, dus waarschijnlijk dezelfde oorzaak. De voorzichtige manier (`careful`) helpt daar ook niet: volgens de log van 1.9 stond die aan en liep de chip vast in de eerste schaduwkaart, bij het tekenen; kopiëren en leegmaken waren klaar. De instellingen van de chip zijn in de logs vrijwel gelijk aan die van driver 0.676.69, waar 3D wel liep.
- Twee fouten van Qualcomms driver 512.676 op een Adreno 740 die anderen gemeten hebben, en die `careful` in 1.9 niet omzeilde: een tekenopdracht die geen kleur schrijft leest verkeerde waarden (https://github.com/igawa6/peanuts-native/pull/850), en welke kant van een vlak wordt weggelaten gaat verloren als er een ander programma komt (https://github.com/igawa6/peanuts-native/pull/845). De schaduwkaart is precies zo'n stap: er hangt een kleurbeeld aan waar het spel niets in schrijft. `careful` schrijft daar nu wel in, maar telt er niets bij op (`needsColour`), en elke Qualcomm-driver van vóór 512.800 krijgt alle instellingen opnieuw bij elk programma (`forgetsStates`, in de log `All states are set again for each program`). Een Adreno 740 met een driver van vóór 512.676.69 is voorzichtig vanaf de eerste start; met een nieuwere tekent hij weer op de gewone manier, en vangt de herkenning van een vastloper het op. In de emulator geeft `SASRT_CAREFUL=1` een goed beeld en vindt de controle van Vulkan niets nieuws. Of dit de vastloper oplost, is op zo'n toestel nog niet gezien. Bevestigd: een Galaxy S23 met 512.676.1 hing in 1.9 en speelt met 1.10 (melding #14). De Z Flip5 van melding #1 ook, maar traag: die stond op High, en de eerste start na een vastloper houdt ook bij wat de chip doet (`Debug Utils are enabled` in de log). Kan het lichter, dan het eerst het wachten vóór elke stap (`waitForAll`, `overlap`): dat stond in 1.9 ook aan en voorkwam de vastloper niet. Een Honor 200 (melding #15) speelt ook met 1.10, na 1.7; welke wijziging dat deed is niet bekend.
- **Vijf dingen in 1.13 voor toestellen die wij niet hebben**, elk uit een log van een speler en uit wat andere projecten op zo'n chip maten (`chooseWays` in `vk_compat.h`, met bronnen). Elk heeft een schakelaar: 1 zet hem op elke chip aan, 0 op geen. Hier is alleen nagegaan dat het beeld gelijk blijft; of het helpt, moeten spelers zeggen.
  - `SASRT_ONEQUEUE`: kopiëren gaat in dezelfde rij als tekenen, op elk toestel (melding #7, Adreno 750). In de logs van spelers heeft alleen de Adreno 750, 830 en 840 een tweede rij; voor de rest verandert er niets.
  - `SASRT_PLAIN`: een Adreno 840 met een driver vanaf 512.842 tekent zoals een pc en vraagt niet meer wanneer een beeld getoond is (`SASRT_PRESENTTIMES`: `present_timing`, `present_id2` en `present_wait2`; de Edge 70 Pro heeft dat ook, en houdt het) (melding #19, Adreno 840: de drukste thread liep in een race op van 1 naar 69 ms en bleef daarna hoog). Welke van de twee het is, is niet bekend. Wordt het daar trager, zet dan eerst `SASRT_PLAIN` terug.
  - `SASRT_ROUGHDEPTH`: op een Adreno 8xx wordt een beeldpunt van de diepte gelezen voor elke stap die ermee verder gaat (melding #11, de blokjes hieronder). **Bevestigd**: op de Red Magic 11 Air (Adreno 830, driver 512.800.72) zijn de blokjes met 1.13 weg.
  - `SASRT_LATEFORMATS`: een Mali van voor Valhall pakt een beeld niet in dat in een tweede formaat gelezen mag worden. DXVK vroeg dat voor bijna elk beeld, terwijl alleen de randverzachting het gebruikt. Zo'n beeld krijgt het nu pas als het gebruikt wordt (`GiveSrgb`) (meldingen #5 en #9, Mali-G52: 9 tot 20 beelden per seconde).
  - `SASRT_FORGETSTATES` (nu ook Arm voor 44.1) en `SASRT_STENCILMASK` (Arm voor 43): fouten in Arms drivers (melding #3, Galaxy A35). **Bevestigd**: op die A35 (Mali-G68, driver 38.1) klopt het beeld nu; of het door 1.13 komt of al door `strideAtDraw` van 1.6, zei de speler niet.
  - Nagegaan: met alles aan is het beeld gelijk aan daarvoor, op twee banen in de emulator en een op de Edge 70 Pro (`dev/parity.py`, `--moments 2`), op de snelle en op de gewone manier. De controle van Vulkan meldt op de gewone manier dat diepte wordt teruggeschreven terwijl het licht haar leest; dat doet DXVK zelf, met dezelfde waarden.
  - Niet gedaan: PowerVR als een pc laten tekenen, wat GameNative doet. Bij de enige bekende speler loopt het goed.
- Een Red Magic 11 Air (Adreno 830) tekent volgens een video van een speler nu en dan een beeld waarin alles wat na het licht komt (lava, lichtpoorten, lichtende doeken) uit losse blokjes van 4x4 beeldpunten bestaat: 14 van de 1824 beelden. De dieptetoets geeft daar per blokje een willekeurig antwoord, terwijl het licht, dat dezelfde diepte leest, klopt. Onze wachtregels zijn volgens de synchronisatiecontrole van Vulkan in orde (`validate_sync`, ruim 1000 beelden met `dxvk.tilerMode=True`). Vermoeden: de port laat de chip de hoekpunten van een stap al verwerken terwijl de pixels van de stap ervoor nog getekend worden, en daarbij gebruikt een Adreno zijn grove diepte (LRZ) te vroeg. Een ander project had op deze chip gaten van 8x8 door LRZ (https://github.com/zortos293/Lichii/pull/854). Een Adreno 8xx wacht daarom nu zoals DXVK het zelf doet (`overlap` in `vk_compat.h`, in de log `A step's vertices wait for the step before`); `SASRT_VERTEXWAIT=1` en `=0` zetten het op elk toestel aan en uit. Of het helpt, is op zo'n toestel nog niet gezien. Zo niet, dan is LRZ uitzetten de volgende poging: elk pixelprogramma zijn eigen diepte laten schrijven.
- `dualSrcBlend` gebruikt de port wel: het licht in een stap (`SRCCOLOR2` in `SlSceneLightPass.cpp`). De Adreno 740 zegt dat hij het kan, maar weigert het programma (`Failed to compile pipeline: -13`), waarom is niet bekend; in 1.3 ontbrak daar dus al het licht. Kan een chip het niet, of weigert hij zo'n programma, dan dempt eerst een eigen vlak wat de lampen al tekenden en komt het licht daar gewoon bij (`ScaleApart` in `SlSceneLightPass.cpp`, sinds 1.11; daarvoor waren het de vier stappen van het origineel). In de emulator is het beeld op vijf banen even gelijk aan het origineel als met `SRCCOLOR2`; hoeveel tijd het op een telefoon scheelt is niet gemeten. Loopt zo'n chip daarmee vast, dan krijgt hij vanaf de volgende start weer de vier stappen (`noAndHung`, in de log `one lighting pass: not possible (18)`). Alleen proberen geeft zekerheid: tot het eerste programma gemaakt is (in de emulator bij de rechtentekst of het begin van het titelscherm, ook in de device test) tekent het spel het licht op beide manieren over elkaar, zodat er nooit een beeld zonder licht is. Een weigering blijft bewaard in `cache/dxvk/blends_two_refused.txt` tot de driver een andere is. `SASRT_REFUSE=1` doet het weigeren na, `=2` laat het onbekend. Op zo'n toestel zelf nog niet gezien.
- `-fms-volatile` in `build_guest.py` moet blijven: het spel gebruikt `volatile` tussen threads en rekent op de volgorde die Microsofts compiler geeft. `-mcpu=generic+lse` hoort daarbij: zonder die vlag gebruikt de compiler `ldapr`, en dat kent de emulator niet.

### Weggelaten en aangepast bij de update van 23 december
De upscaler- en vertragingsbibliotheken zijn eruit. Wat het spel daarvan aanroept is leeg in `guest/src/replaced/`, zodat zijn code verder gelijk blijft.

### De update van 25 december (twintig commits, samengevoegd zonder botsingen in de code)
- Wat hij brengt: reparaties van fouten uit het origineel die geheugen beschadigen of laten vastlopen, deeltjes die bij elk beeldtempo even vaak ontstaan, schaduwen zonder ronde naad tussen de delen van de schaduwkaart en zonder verre schaduwen die ingroeien, een vastloper tijdens het laden van een baan, en de licentie (GPL 3, de onderdelen van derden uitgezonderd). `LICENSE.txt` is nu die van Tyaap.
- De schaduwmaskering laat een deel nu rond zijn eigen midden overlopen in het volgende. De lichtstap doet dat overlopen zelf en vraagt de straal daarvoor aan de maskering (`SlSceneOnePass_UnblendedRadius` in `SlScenePSSMMaskTask.cpp`), zodat de twee niet uit elkaar kunnen lopen.
- De nieuwe code gebruikt `std::mutex` (lijst van racelijnvolgers). De C++-bibliotheek zit niet in het spel; `guest/src/runtime/windows.cpp` levert het slot. Zonder dat meldt de lader "NOT AVAILABLE" en doet het slot niets: na elke update `build/undefined.txt` nalopen (`link_guest.py` noemt het aantal).

## Valkuilen
- **`qsort` moet precies die van Visual C++ zijn** (`guest/src/runtime/sort.h`): racers met een gelijke stand komen anders in een andere volgorde dan op de pc, en de plek bepaalt welke items je krijgt. Met een heapsort stond de speler in de Battle-arena op plek 10 in plaats van 1. `test/sort_test.py` vergelijkt met de bibliotheek van Windows zelf.
- **Vergrendelde buffers.** Het spel schrijft in een kopie onder de 4 GB; bij `Unlock` gaat alleen het vergrendelde stuk naar de echte buffer. Op Windows valt schrijven buiten dat stuk niet op, hier geeft het rommel in beeld. Het origineel deed dat op twee plekken, hersteld: water (`Water13Renderable_Platform.cpp`) en exemplaren van modellen (`SlModel.cpp`). Bij nieuwe grafische fouten hier eerst kijken.
- **Pointer naar een lidfunctie** is hier 8 bytes en op Windows 4. In vier waterstructuren verschoof daardoor alles erna: golven, peil, spetters, draadwerk op Afterburner. `ClassWaterCallback.h` bewaakt de maat.
- **Wijziging in een header** van het spel: alles opnieuw bouwen wat hem gebruikt. "0 failed" moet er staan, anders linkt het vorige resultaat stilletjes mee.
- `SART_AMBIENTOCCLUSION=0` pakte in de lichtstap een plaatje dat er dan niet is; hersteld.
- **Oudere Android.** De app draait vanaf 11, maar wordt gebouwd tegen de nieuwste; wat er in 11 nog niet was, valt pas daar om. `dev/check_android_versions.py` noemt elke aanroep die een nieuwere versie nodig heeft. Er mogen er alleen staan achter een `SDK_INT`-controle.
- **Ontbrekende functie.** Vraagt het spel iets wat `host` niet heeft, dan stopt `build_host.py`. Eerder kwam er stilletjes 0 terug; zo deden de SRW-sloten van Windows niets.
- De app moet met `CATEGORY_LAUNCHER` gestart worden, anders opent het icoon tijdens het kopieren een tweede scherm.
- Bestanden eerst echt op de schijf, dan pas het merkteken dat ze er zijn (`SafeFiles.settle`): na uitvallen vlak na de eerste start stond `game.macho` er met 0 bytes.

## Draaien in de emulator
- Starten: `%LOCALAPPDATA%\Android\Sdk\emulator\emulator.exe -avd sasrt_big -gpu host -no-snapshot -crash-report-mode never`. Snelheid daar (4 tot 7 beelden per seconde in een race) zegt niets over een apparaat.
- Zonder app: `python dev/run_game.py <naam> <seconden> --race [VAR=waarde ...]`. Met app: `dev/put_app.py` en `dev/play.py`.
- In de echte app leest het spel bij elke start ook `Android/data/nl.sasrt.app/files/options.txt` (een VAR=waarde per regel). Na het testen weghalen.

| Variabele | Wat |
|---|---|
| `SART_AUTORACE=beker,baan` `SART_AUTOHUD=1` `SART_SKIPINTRO=1` `SART_SEED=5` | meteen een race in, steeds dezelfde |
| `SART_HIDEHUD=1` | zo'n race zonder racescherm, gokkast en baanlogo, zoals in de device test |
| `SART_AUTOEVENT` `SART_AUTOMENU` `SART_MENUKEYS` `SART_PAUSETEST` | een onderdeel, menu of pauze openen |
| `SART_ONELAP=1` `SART_GIVE=<item>` `SART_HUDTEST=1` | een ronde, een item in de hand, alle meldingen achter elkaar |
| `SART_TOUCHMODE=mobile\|windows` `SART_LANGUAGE=0..4` `SART_SAVEFILE` | bediening, taal (Engels, Frans, Duits, Italiaans, Spaans), eigen voortgang |
| `SASRT_TOUCH="start,x,y,x2,y2,seconden;..."` | vingers op het scherm, x en y in duizendsten |
| `SASRT_TILT=rechts,achterover` | kantelen in graden, zonder sensor |
| `SASRT_SIZE=BxH` `SASRT_SHOTS=<seconden>` | maat van het beeld, en hoe vaak er een bewaard wordt |
| `SASRT_FULLHZ=1` `SART_FRAMECAP=0` `SASRT_PASSTIMES=1` | meten zonder limiet, tijd per tekenronde |
| `SART_LIGHTWAYS` `SART_ONEPASS` `SART_SHADOWSHARED` | varianten van de lichtstap vergelijken |
| `SART_ORIGINAL=<som\|all>` | tekent zoals het origineel: laat de genoemde snelheidstrucs weg (`SlSceneShortcuts.h`) |
| `SART_PARITY=<updates>` `SART_PARITY_WAYS` | de beeldtest: hetzelfde stilstaande beeld op meerdere manieren (`dev/parity.py`) |

De rest staat bij `SartTestHooks.h` en in `host`.

## Besturing
### iOS tegenover Windows
Uit de knoppentabel in de iOS-app (`ControlSchemeList::Init_Touch`) en die van Windows (`g_ControlMappings_AltControl2`). Beide komen uit dezelfde code.

| | Windows | iOS |
|---|---|---|
| Gas | automatisch (`AssistPedals`) | automatisch (`GetAutoThrottleLevel`) |
| Sturen | stuurknop | stuurknop, komt naar de duim |
| Drift/rem | eigen knop | eigen knop |
| Stunt | aparte knop, ver slepen (0,75) | snel vegen op de driftknop |
| Item | knop, richting met de stuurknop | knop, richting door te vegen op de knop zelf (0,12) |
| All-Star | via de itemknop | aparte knop, kopen met ringen of sterren |
| Achteruitkijken | knop | niet in het racescherm |

**Keuze in de launcher: Mobiel (standaard) of Windows** (`SART_TOUCHMODE`, `TouchMode.h`). Die keuze wisselt knoppen, racescherm, introductie, pauzemenu en de waarden voor kantelen samen; er is geen mengvorm. Met een controller verschijnt altijd die van Windows. Bij Mobiel is er geen minimap, zoals op iOS; bij Windows wel.

### De knoppen van iOS
- `TouchLayout.h` heeft de plekken (volgens de formules hieronder, vanaf de echte schermhoeken), `TabletObject.cpp` de animaties, `TouchPictures.h` laadt de plaatjes (`touch_ios.tex`). Ontbreekt een van de bestanden die de app maakt, dan blijft dat deel zoals op Windows.
- 60 beeldjes per seconde: in 10 naar rood en terug bij indrukken, binnenschuiven in 10, de blauwe bol groeit in 10 als er een item komt, pijlen boven en onder het item in een lus van 150 zolang het vooruit en achteruit kan. Zonder item: een donkere schijf met een plus.
- **Item in de knop**: het plaatje past binnen de ring (0,1784 tegen een ring van 0,1876 beeldhoogte). **Teller** (x2 tot x9): plek en maat precies als op iOS, rechtsboven op de ring. Daar is het plaatje 30 x 22 pixels; het onze is acht keer zo scherp, met de cijfers uit de pc-bestanden (`host/art/badges.cpp`).
- Items zonder richting (All-Star, boost, schild, blast, handschoen, de aanval van de eerste plaats) hebben geen pijlen, zoals `HUDObject_TabletWeapon::SetPrimaryWeapon` (0x45278c).
- De All-Star-ster komt uit `HUD_OBJ_STARBAR_V2`, niet uit de itemweergave; beide staan samen op de itemknop.
- Weggelaten: de betaalde All-Star-knop, de losse stuntknop en achteruitkijken. In het pauzemenu en op de uitlegpagina's: "GET MORE RINGS", "MORE GAMES" en "ALL-STAR MOVE [TAP]".
- De blauwe knop toonde op iOS zelf een rood randje; dat is alleen aan de rand weggehaald.
- De eerste versie had verwisselde hoekpunten in `HUDInstance.cpp` (stuurknopje ging niet opzij), en op een breed scherm lagen de raakvlakken naast de knoppen. Beide hersteld.

### Stunts op de driftknop
`StuntSwipe.h`. Afstand en snelheid zijn die van iOS (`ReadControl` in het iOS-programma, 0x3271d0): 0,12 x 1,1 van 0,3 x de breedte van het 16:9-vlak, dus ongeveer 4% van de breedte, met 0,75 per seconde of meer. De veeg moet op de knop beginnen en geldt een enkele spelstap.

**Hoe er gemeten wordt wijkt sinds 25 december met opzet af van iOS.** iOS meet vanaf een punt dat onder een rustende duim elke 0,25 s opnieuw begint, en ook binnen een lange veeg. Op een telefoon van 121 mm breed (16:9-vlak) gaf dat, met de duim al op de knop:
- een veeg van 8 mm lukte maar in 51 tot 82% van de gevallen (iPhone 5: 91 tot 95%, want daar is dezelfde fractie 3,5 in plaats van 4,8 mm);
- een veeg vanaf 14 mm telde meestal twee keer, en een tweede keer tijdens een stunt breekt die af (`RacerStunt::AdvanceStunt`: `GetCanTriggerStunt` is dan 0).

Nu wordt over de laatste ogenblikken van de aanraking gekeken: een veeg telt altijd precies een keer, hoe lang ook, tot de duim vertraagt; de weg terug naar waar de veeg begon telt niet. `test/swipe_test.py` loopt vegen van 6 tot 25 mm af, op elk moment en in 60 tot 200 ms. Een duim die tijdens het driften sneller dan ongeveer 20 mm/s schuift, kan iets vaker een stunt geven dan op iOS.

Alleen de afstand meten was fout: dan deed de boot in Ocean View stunts tijdens het driften.

### Itemknop
Tik = gewoon, omhoog = vooruit, omlaag = achteruit (`TouchSwipe.h`). De wachttijd voor "vasthouden" telt per getekend beeld, zodat een haperend beeld geen veeg opeet.

### De stick
Het knopje gaat bij elk getekend beeld naar de nieuwste plek van de vinger; het sturen zelf blijft in de spelstap. Android bundelt vingerbewegingen op de maat van het scherm en dat loopt soms niet gelijk: `GameActivity` vraagt daarom bij elke aanraking `requestUnbufferedDispatch`. Gemeten over 570 beelden: 16 keer stil en 16 sprongen zonder, 0 en 3 met.

### Kantelen
Indeling van iOS: itemknop links, driftknop en pauze rechts, twee knoppen op hoogte hoog, midden of laag (`TouchLayout.h`). De sensor loopt alleen zolang ermee gestuurd wordt (`h_WantTilt`, `host/app/tilt.cpp`).
- De sensor gaat door de formule van het origineel voor een versnellingsmeter (`SlTiltReader::FromGravity`). Tot en met 1.9 stond daar het verkeerde teken in: rechts kantelen stuurde naar links, en het beeld draaide met het toestel mee in plaats van ertegenin (melding #13, Galaxy A57; gold voor elk toestel). Nagedaan met `SASRT_TILT=20,30` en `=-20,30` en `-tilt`.
- Mobiel heeft de waarden van iOS, Windows die van de pc (`RacerHoverSetup`): vol sturen bij 25 of 22 graden, en het beeld draait voor 60% of helemaal terug. De rest van die lijst is gelijk. Uit de iOS-app 2.0.4: de constructor op `0x2a49f0`, waarvan `0x3be5cc` bij kantelen nummer 7 kiest; iPhone en iPad hebben dezelfde.
- Bevestigd op de Galaxy A57 met 1.10; het voelt daar iets vertraagd. Het beeld draait in het origineel met een veer (stijfheid 15 op pc en iOS): na 0,4 s halverwege, na 1 s bijna klaar. Het sturen heeft geen veer. Reageert dat ergens te laat: `tilt.cpp` neemt Androids zwaartekrachtsensor, die gefilterd kan zijn; pc en iOS nemen de ruwe versnellingsmeter.

### Terug-knop van Android
Pauzeert een race met touchknoppen, en gaat in elk menu een stap terug. Hij komt binnen als eigen toets, niet als Escape van een toetsenbord.

## Pauzemenu en opties van iOS
- `MobilePauseMenu.cpp` (de ronde knoppen), `MobileOptions.cpp` (de opties) en `MobilePauseScenes.cpp`; de schermen, letters en teksten staan in `pause_ios.bin`, dat de app maakt (`host/art/pause_menu.cpp`). De echte objecten en bewegingen van iOS, 30 beeldjes per seconde, in vijf talen.
- Pagina's: geluid, kantelen, touch en de instellingen van de gekozen manier van sturen, met de tegels eronder zoals op iOS. Een tegel van een manier van sturen schakelt meteen over.
- **Opties in het hoofdmenu** (`cOptionsMobile.cpp`): dezelfde pagina's, met twee tegels erbij: makers en standaardinstellingen. In de Windows-stand en met een controller opent de lijst van de pc-versie.
- **Scherpte.** De plaatjes van iOS zijn gemaakt voor 1136 x 640 en staan op een telefoon bijna twee keer zo groot; grotere bestaan er niet. Daarom gaan ze twee keer zo groot in het bestand en worden hun randen smaller gemaakt (`WithNarrowEdges`). De letters zijn die van de pc-versie.
- De twee extra iconen staan in `iosmainfe_en`, dat de app pas sinds `Art.VERSION` 4 bewaart. Wie de .ipa eerder gaf, ziet een ster en een groter pijltje tot de .ipa opnieuw gegeven is.
- Opnieuw starten kostte op iOS ringen; hier staat alleen het woord op de knop. In een Grand Prix ontbreekt die knop, zoals op iOS.
- **Omgekeerd vliegen en omgekeerde stunts.** Vliegen betekent in beide versies hetzelfde. Bij stunts zei de Windows-versie AAN waar iOS NEE zegt voor dezelfde stunts. Nu geldt overal de betekenis van iOS, ook in de menu's van de Windows-versie.
- **Bewaren.** Het origineel onthield de manier van sturen, de hulp bij het sturen en de hoogte van de knoppen alleen vanuit het hoofdmenu, en vergat er twee bij het laden. Nu ook vanuit het pauzemenu (`cASNProfile.cpp`).

## Racescherm van iOS
- `host/art/race_screen.cpp` zet de iOS-onderdelen om naar `hud_ios.bin` en `intro_ios.bin`; `HudOverlay.h` zet ze voor die van Windows.
- De balk van "FINISHED!" (`RESULT_OVERLAY`) bleef na "Replay race" de hele race staan (melding 11): het spel laat hem aan staan, en zijn eerste stand heeft bij Windows geen breedte, bij iOS wel. `HUDObject_GMEliminated::Reset` zet hem nu uit. Nagespeeld in de emulator: voor de wijziging bleef hij staan, erna niet.
- Het iOS-scherm is 1024 x 768 en houdt zijn pixelmaat, in het midden (`SiffRendererEm::Initialise`). Op 1136 x 640 is dat schaal 1,2.
- iOS heeft ankers voor 4:3, 3:2 en 16:9; de dichtstbijzijnde vorm wint (`HUDManager::SetupAspectAnchors`). Hier schuiven ze mee naar de echte schermrand.
- Naamplaatje 1 tot 9 heet op iOS `_1` tot `_9` en op Windows `_0` tot `_8`. Zonder omzetten hingen gezicht, naam en levensbalk bij de verkeerde racer. Alle 35 racers hebben een eigen gezicht, behalve Charmy Bee en de ongebruikte plek (ook op Windows niet).
- Naamplaatje: schaal van het spel x 1,2, en x 1,25 waar levens getoond worden. Een melding rechts schuift zo ver als de tekst breed is.
- De infoknop in de introductie (uitleg van de betaalde versie) is weggelaten. De Japanse iOS-versie heeft zelf geen "tik om door te gaan".
- De gewone Time Attack houdt het paneel van de pc: iOS heeft die stand niet (de groep `TIME_ATTACK` ontbreekt in het scherm). De tijdritten van de World Tour wel; dat paneel is overgezet.

### Elke schermvorm
Onderdelen hangen aan de echte rand van het scherm, van 4:3 tot 21:9 en breder, ook bij de Windows-indeling (`SiffScreenFit.h`, `HudOverlay::EdgeShift`). Vlakken over het hele scherm en donkere hoeken in menu's lopen door tot de rand.

De menu's gaan via `ScreenEdges.cpp`, bij het laden van een bestand:
- `kSides`: welk onderdeel hoe ver naar links of rechts gaat, in procenten van de zijrand. Wat in een groep zit gaat mee; staat het zelf ook in de tabel, dan telt dat op.
- `kMovers`: wat van de ene plek naar de andere beweegt en op elke plek een ander deel van de weg moet.
- Wat van buiten beeld komt, begint buiten het echte beeld. Dat gaat vanzelf: een beweging van minstens 30% van het scherm die buiten 16:9 eindigt.
- Vensters in het midden, de uitslagenlijst en de helften van een gedeeld scherm blijven staan.
- Alleen opzij: op een scherm dat hoger is dan 16:9 blijven de gewone menu's in het midden, op volle breedte.

## Snelheid (Motorola Edge 70 Pro, Mali-G720 MC8, 2772x1272)
**60 beelden per seconde op volle resolutie zolang het toestel koel is.** Zonder limiet 65-71. Rond 40 graden behuizing houdt het toestel de videochip op 858 MHz (koel tot 1508): dan 40 tot 57. Aan die grens is niets veranderd.

### Wat hielp, zonder zichtbaar verlies
- **Licht in een stap** (`guest/src/scene/SlSceneOnePass.cpp`): zon met schaduw, omgevingslicht, donkere hoekjes en mist samen, lucht overgeslagen. Kan het niet (meer zonnen, gedeeld scherm), dan de vier stappen van het origineel. `SART_ONEPASS=0` uit, `=2` vergelijkt.
- **Halve precisie waar het spel dat aangeeft** (`d3d9.useFP16`), behalve voor alles wat naar een textuurpositie leidt (`KeepCoordinatesPrecise`): anders korrelt chroom.
- **Minder losse rondes over het hele beeld**: kopie + water + doorzichtig in een, randverzachting + HUD in een, schaduwkaart in een keer gewist.
- **Onnodig wachten weg** (`getShaderPipelineStages` in `dxvk_device.cpp`): de wachtregels noemden geometrie- en tessellatiestappen, die Direct3D 9 niet heeft. 4 tot 6 beelden per seconde op Sky Sanctuary en Shinobi. `SASRT_GEOMETRYWAIT=1` zet het terug.
- **Schaduw op halve maat** (`HALF` in `SlSceneLightShaders.h`): het hele filter een keer per vier pixels, met de diepte erbij; klopt die niet (randen, verte), dan rekent de pixel zelf. 1,2 tot 1,5 ms sneller, en maar 0,1 tot 0,4% van de pixels meer dan 8 stappen anders dan de volledige berekening. `SART_SHADOWSHARED=2` deelt met de buren, `=0` elke pixel zelf.
- Kopie van het beeld voor water alleen als iets hem leest, natuurkunde op 60 Hz.
- **Geen hulpthreads voor het buigen van modellen** (`SlModel_SkinThreads`, op de telefoon 0): de drie threads van Re-Transformed wachtten vooral in een lus en kostten een derde kern. De tekenthread is zonder hen even snel. `SART_SKINTHREADS=3` zet ze terug.
- **De chip wist de tussenbeelden van de scène zelf** (`SlSceneGBufferTask_ClearEach`) in plaats van met een vlak over het hele scherm: 0,3 ms per beeld, en in de beeldtest geen verschil.
- **De videochip bewaart zijn klaargemaakte programma's** (`host/dxvk/vk_pipeline_cache.cpp`, `pipelines.bin` in de cachemap). Op Android moet de app dat zelf doen. Zonder: bij elke start 2,8 s werk, verspreid over de rit als haperingen tot 81 ms. Met: 0,06 s, hoogstens 1,5 ms per keer; alleen de eerste start is nog als vroeger. `SASRT_PIPELINECACHE=0` zet het uit; `run.log` noemt de aantallen (`Pipelines:`).
- DXVK bewaart vertaalde programma's op het apparaat; het versienummer bevat een som van de vertaler, dus na een wijziging vervallen ze vanzelf.

Op 858 MHz ging Billy Hatcher daarmee van 21,4 naar 19,2 ms per beeld. Stroom: ongeveer 7,9 W, en 2,5 W met een heel klein 3D-beeld; het zit dus in de pixels.

### Een race die 49 haalt in plaats van 60
- **Melding in beeld**: Android zette het scherm dan op 144 Hz en hield het spel op 48 (144 / 3). `GameActivity.holdScreenRate` laat het venster zelf om de schermstand vragen; met het meldingenscherm open blijft het nu 60. Namaken: `cmd statusbar expand-notifications`.
- **Ultra** op Ocean View haalt 37 tot 52, High 59 tot 60, Medium 60 (koel toestel). Een race op "Medium" bleek Ultra: programma's die alleen Ultra gebruikt (`POINTS=7`, `REACH=1`) stonden daarna voor het eerst in de opslag van DXVK. Bij Algemeen was niet te zien welk niveau aanstond; nu wel. `run.log` begint sindsdien met de instellingen (`options:`).

### Wat niet hielp (niet opnieuw proberen)
- Compressie van tussenbeelden: de Mali-G720 van de Edge 70 Pro comprimeert ze al, in elk formaat dat wij gebruiken (nagevraagd met `VK_EXT_image_compression_control`). Op een Mali van voor Valhall (G52) waarschijnlijk niet: zie `lateFormats` hierboven bij 1.13. Het verkleinen voor de gloed leest al met vier gefilterde punten.
- Van voor naar achter tekenen; schaduwkaart in 16 bits; twee kijkrondes in de schaduw; uitzonderingen in een lus; de overgang tussen schaduwkaarten over de buren verdelen; meer beelden vooruit (`SASRT_AHEAD`); randverzachting of scherpere texturen uitzetten (hooguit 1 beeld).
- Threads vastzetten op snelle of zuinige kernen, hints uitzetten, `APerformanceHint_setPreferPowerEfficiency` (juist meer stroom), `floatEmulation` anders, mengen uitzetten zonder lampen, minder kijkpunten in de halve schaduw (patroon zichtbaar).
- Donkere hoekjes delen met de buren: het beeld wordt te donker, of wijkt na het vervagen 5 tot 8% af.
- Kleurstap en randverzachting samen: de randverzachting heeft de kleuren van de buren nodig.
- **Diepte lezen en schrijven in een vaste indeling** (zat er tot 24 december in, scheelt 0,1 ms): de Mali geeft dan soms per blokje een fout antwoord op de dieptetoets. Zwarte of felle blokjes van een paar beeldpunten, een of twee beelden lang, op de randen van verre rotsen en bomen. DXVK wisselt nu weer zelf van indeling.
- Wereld en licht in een keer tekenen (`VK_KHR_dynamic_rendering_local_read`): wegschrijven en teruglezen kosten samen maar 0,45 ms, terwijl de diepte dan apart vooraf moet (0,7-0,8 ms).
- Eerst de diepte tekenen: zonder bladeren en hekken geen winst, met die erbij trager.
- **Afgewezen**: grover inkleuren (`VK_KHR_fragment_shading_rate`). De chip kan het, maar het kost beeldkwaliteit.
- **Eruit gehaald op 25 december, want niet gelijk aan het origineel:**
  - *Kleinere kleurdiepte voor de heldere tussenbeelden* (11/11/10 bits in plaats van vier keer 16, in de patch van DXVK). Die beelden hebben dan geen vierde kanaal meer, en het spel gebruikt dat: de kleurstap vermenigvuldigt het beeld met de belichting die in het vierde kanaal van het gloedbeeld staat (zonder dat kanaal stond de belichting vast op 1), lampen en glas lezen het vierde kanaal van het beeld, en de scherptediepte van de menu's bewaart er haar onscherpte in. Gevolg: te donker of te licht beeld per baan, zwarte startlampen, een wazig hoofdmenu. Kost 6% beelden per seconde (videochip 8% meer werk).
  - *Compacter programma voor de donkere hoekjes*: rekende de plek van een beeldpunt net anders uit dan het origineel, wat ver weg (de eilanden in het hoofdmenu) een heel voorwerp lichter of donkerder maakte. Leverde 1,5% op.
  - *Kleurstap met een deling in plaats van drie*: leverde niets meetbaars op en gaf losse afwijkende beeldpunten op randen.

### Wat elke instelling kost
ms per beeld op Billy Hatcher, 858 MHz; twee gelijke races verschillen tot 0,3.

| | ms | | ms |
|---|--:|---|--:|
| High (100%) | 19,16 | omgevingsschaduw uit | 17,24 |
| 90% | 16,66 | omgevingsschaduw 2 / 3 | 26,09 / 40,80 |
| 85% | 15,41 | randverzachting uit | 19,17 |
| 75% | 12,87 en 13,34 | textuurfilter uit / 16x | 18,87 / 20,10 |
| 60% | 11,02 | auto's 0 | 18,16 |
| 50% | 10,14 (processor) | bewegingsonscherpte aan | 19,20 |
| schaduwen 0 / 1 / 3 | 18,95 / 19,00 / 19,88 | schaduwranden 2 | 19,36 |

Hele standen: Low 9,31, Medium rond 13,1, High 19,16, Ultra 28,33. Op Ocean View: High 20,57, spiegelend water 21,34, water 0 / 3: 20,87 / 20,76.
In Low staat dus alleen lager wat echt helpt: resolutie, omgevingsschaduw en auto's. `PhoneSceneScale` rondt af op vier pixels, anders kan de lichtstap niet in een keer.

### Very low
35%, geen schaduwen (`SART_SHADOWLEVEL=-1`), licht zonder glans (`SART_LIGHTLEVEL=0`) en het eenvoudige automodel voor iedereen, ook de speler (`SART_MODELLEVEL=-1`). De apparaattest behandelt hem als elke andere stand.
Waarom deze vier: Redmi 12 (Mali-G52, 2460x1080, High) doet 417 ms over een beeld: licht 120, wereld 64, occlusie en schaduwmasker 39, kleurstap 30, lucht en water 22, schaduwkaart 19, FXAA en HUD 11, gloed 7.
Videogeheugen in dezelfde race (emulator, `DXVK_HUD=memory`): High 1372 MB gepakt en 971 gebruikt, Very low 866 en 586. Sinds 1.13 pakt DXVK het op Android in brokken van hoogstens 64 MB in plaats van 256 (`LargestChunkSize` in `dxvk_memory.cpp`); in een andere meting ging Very low daarmee van 1186 naar 916 MB en High van 1368 naar 1194, bij evenveel gebruik en dezelfde snelheid. Texturen op half of kwart maakt daarna 29 MB uit.
Moto G05 (Mali-G52, 3,7 GB): Android stopt de apparaattest door geheugentekort, ook op een scherm van 642x288 en dus niet door de resolutie. Op het laagste daar 2,3 tot 2,5 GB voor het hele spel; races 45 tot 58 beelden per seconde, het drukst bezette deel van de processor 19,6 ms en de videochip 21,0.

## DXVK
- `host/dxvk/vk_compat.cpp` vervangt `VK_KHR_maintenance5/6`, `load_store_op_none` en `nullDescriptor` als de driver ze niet heeft. Een leeg textuurslot krijgt een zwart plaatje; leeg laten gaf GPU-fouten die de emulator lieten crashen.
- Een venster op Android krijgt RGBA8 (BGRA bestaat er niet).
- Staat een groot scherm rechtop, dan geeft `dxvk_presenter.cpp` `preTransform = ROTATE_270` met breedte en hoogte verwisseld; Android draait bij het samenstellen, zonder extra stap. `SurfaceControl.setGeometry` (scheef) en `TextureView` (soms een half beeld) deugden niet.

## Gelijk aan het origineel: de beeldtest
Elke snelheidstruc in het tekenen heeft een schakelaar (`guest/include/SlSceneShortcuts.h`). Met alle schakelaars om tekent de port een beeld zoals de pc-versie. `dev/parity.py` zet in elke baan op vaste momenten de wereld stil (`guest/src/test/ParityTest.cpp`), tekent hetzelfde beeld op beide manieren en telt de verschillen. Twee keer dezelfde manier geeft precies 0 verschil.

Bewust anders dan het origineel: dingen die in beeld springen. Bij elke baan hoort een lijst van de makers met wat er vanaf elk stuk te zien is, en op acht banen klopt die niet (de regenboog van Ocean View ontbreekt bijvoorbeeld bij de start). `guest/src/scene/SlAlwaysDrawn.cpp` noemt per baan wat toch altijd getekend wordt. Manier `128` van de beeldtest laat dat weg en geeft het beeld van het origineel; `all` doet dat niet. De hele lijst uitzetten kan niet: dat is vaak anderhalf tot twee keer zoveel tekenwerk, dit hooguit een paar stuks per beeld. Gevonden met `dev/missing.py` op zo'n 120 momenten per baan, vooral in ronde 1. Kleine dingen kunnen dus nog ontbreken; niet naast de echte pc-versie gelegd.

Wat geen schakelaar binnen een rit kan tonen (een textuurformaat, de rekenprecisie van de programma's, telefoon tegenover emulator) vergelijkt `dev/parity_runs.py` tussen twee ritten. Dat kan alleen aan de startlijn (`--moments 2`): daar staat de camera in elke rit op dezelfde plek. Wat daar vanzelf beweegt (vlaggen, sneeuw, het inschuivende racescherm) vindt een derde rit met dezelfde instellingen als de eerste, en telt niet mee. Zo kwam op 25 december uit dat de kleinere kleurdiepte het hele beeld veranderde (zie "Wat niet hielp"): de test binnen een rit zag dat niet, omdat beide manieren van tekenen er evenveel last van hadden.

Stand op 25 december 2026, emulator, High, met de volle kleurdiepte. Deel van de beeldpunten dat meer dan 8 van 255 verschilt van het origineel:

| | Ocean View | Chilly Castle (Billy Hatcher) | Shibuya Downtown |
|---|--:|--:|--:|
| licht in een stap | 0,13 - 0,44% | 0,69 - 0,82% | 0,41 - 0,58% |
| elke andere truc (kopie alleen als iets hem leest, vier punten per keer lezen, doelen wissen, rondes samenvoegen) | 0 | 0 | 0 |

- De menu's (hoofdmenu, loopbaan, World Tour, evenement) zijn precies gelijk: 0 beeldpunten verschil.
- Wat overblijft is de lichtstap: schaduwranden (de schaduw op halve maat en een ander patroon van gelezen punten dan het filter van Re-Transformed) en ruis op ruiten evenwijdig aan de zon. Drie keer vergroot is het naast elkaar niet te onderscheiden.
- De lichtstap laat het vierde kanaal van het beeld zoals het origineel: de zon van het origineel schrijft er 0, de stappen erna geven door wat er staat. Stond daar 1, dan werden lampen zwart (startlampen van Shibuya Downtown).
- Eerdere meting (24 december, nog met de kleinere kleurdiepte, alle twintig banen, telefoon en emulator): gemiddeld 0,24% boven 8, hoogstens 1,7%; ook op Low, Medium, Ultra en schaduwstand 0 en 1.

## Beeld: wat zo hoort en wat niet
- De witte vlakken met trapranden op de motorkap van de taxi horen zo: het spel spiegelt een vast plaatje van een stad van 128x128 in de lak. Ook de korte oranje flits na "GET READY" zit in de pc-versie.
- Donkere ruitjes op de kofferbak die aan en uit springen (schaduw dunner dan een punt van de schaduwkaart) ook: in 18 tot 43% van de beelden op de pc, 33% hier. Zo gelaten.
- Sinds de update van 25 december loopt er geen ronde overgang meer door de schaduwen die met de camera meeschuift, en groeien verre schaduwen niet meer in bij het naderen (reparaties van Tyaap in Re-Transformed).
- Grove traptreden in schaduwen in de verte (palm op de muur en de tempel van Ocean View) horen zo: een punt van de verre schaduwkaarten is daar tientallen beeldpunten groot, en ook het gladde schaduwfilter van Re-Transformed verzacht over minstens 1,5 punt (`SlShadowSmooth_Set`). Op 24 december is kort over 3 punten verzacht; dat week in 5% van de beeldpunten af van het origineel en gaf tijdens het rijden een zichtbare overgang waar de schaduw scherper werd. Teruggedraaid.
- Hersteld: de laagste schaduwstand tekende drie lagen in plaats van de twee van het origineel; de lichtstap kan nu ook met twee overweg. De verste laag vervaagt niet meer waar het origineel hem de hele wereld laat dekken (schaduwstand 0 en 1), en er is geen grondmist meer als de mist uit staat.
- Hersteld (25 december): de belichting. Het spel past de helderheid aan op wat in beeld is, en dat stond op de telefoon stil door de kleinere kleurdiepte (zie "Wat niet hielp"). Donkere banen zijn nu lichter, zoals op de pc; startlampen en ander glas gloeien weer; het hoofdmenu is scherp waar het hoort.
- Hersteld: watervallen ontbraken en water was te donker. De schaduwtaak zet de schaduwkaart in textuurplek 7 voor alles wat later zelf zijn schaduw leest (water, doorzichtige dingen). De lichtstap gebruikte die plek voor het derde lichtvolume en gaf hem niet terug. Nu wel (`SlSceneLightPass.cpp`, `PutBack`).
- Op etalageruiten evenwijdig aan de zon (Dream Valley) toont ook het origineel schaduwruis, bij ons met een ander patroon.
- Hersteld: bij de wissel van camera was een beeld lang de oude nog te zien. Een overgang begint nu op zijn eigen tik (`SumoToolFader_Behind`).

- Na Restart staat een rollende steen van Ocean View soms een beeld lang midden op de weg. Volgens de code doet de pc-versie dat ook: een object gaat aan met de houding van zijn vorige keer, want zijn animatie rekent pas in de volgende tik. Een fix (de beginhouding meesturen bij het aangaan) werkte, maar is op verzoek teruggedraaid: zoals op pc.
- Hersteld: wisselt een object van animatie (de octopus van Ocean View), dan was er een beeld halverwege de twee houdingen. Nu springt het meteen, zoals in het origineel (`SeAnimationSample::IsCut`).
- De stenen verdwijnen daar door een luik in de weg; van laag gezien lijken ze op te lossen. Hoort zo.
- Schaduwen lopen tot 400 eenheden van de camera en vervagen daar; die rand schuift mee tijdens het rijden. Dezelfde afstand als de hoogste stand van de pc-versie, op elk niveau van de app.

## De app
Een app, `nl.sasrt.app`, "Sonic Transformed" onder het icoon, zoals de iOS-app heet. Zonder de bestanden van de speler heeft hij een kaal uiterlijk en een eigen icoon.
- **Het icoon van iOS**: Android laat een app zijn icoon niet wijzigen, en er mag niets van SEGA in zitten. Daarom vervangt de app zichzelf na het kopieren door dezelfde app met het icoon uit de `.ipa` erin. Die is voor iedereen met dezelfde `.ipa` op de bit gelijk, dus `own_package.py` maakt hem bij het bouwen alvast en ondertekent hem met de uitgavesleutel. Alleen die handtekening gaat mee. `build_apk.py` doet daarna na wat een toestel doet en stopt als er iets anders uitkomt.
- **Op de bit gelijk**: niets van Android mag aan het icoon rekenen (`IconFile`), en `ApkMaker` schrijft de zip altijd op dezelfde manier. Verander je een van die twee, dan klopt een oude app nog steeds: hij heeft zijn eigen handtekeningen bij zich.
- **Welke iconen**: `iTunesArtwork` (600x600, staat los naast de app) en het grootste `AppIcon*.png` (152x152, in Apples eigen soort PNG) van elke `.ipa` in `paths.json` (`ipa` en `more_ipas`). Een onbekend icoon: de app houdt het gewone.
- **Verplicht**: zonder die vervanging kom je niet verder. Gekeken wordt of de app met het icoon echt draait, niet of de schakelaar van Android aan staat. Die schakelaar komt voor het kopieren.
- **Andere iOS-versies**: 1.1 (1.1.529614) heeft dezelfde 16 bestanden met een andere inhoud, en alles werkt ermee. Het icoon van de app zelf is in 1.1 en 2.0 op de bit gelijk, alleen `iTunesArtwork` verschilt. Tussenliggende versies hebben dus waarschijnlijk een bekend icoon. Lukt het maken van de knoppen niet, dan `Art.lacksTouch`: Windows-knoppen.
- **Niet gedaan**: een tweede sleutel in de app die door de uitgavesleutel is goedgekeurd. Die kan iedereen eruit halen en er een nep-update mee maken.
- **Aanleveren**: map, .zip (ook Deflate64), .rar, .7z, .tar(.gz/.xz), .ipa, ook in elkaar. De app zoekt zelf uit wat het is, in welk vak het ook gekozen wordt. Controle: alle bestanden er, lengte volgens de inhoudslijsten, juiste .exe. Bij .7z en .rar vooraf alleen op naam, de rest tijdens het kopieren.
- **SEGA in de broncode**: Re-Transformed bevat kant-en-klare shaders en tabellen die letterlijk in het .exe staan (845.475 bytes). `take_out.py` haalt die uit `game.macho`; de app zet ze terug uit het .exe van de speler (`Image.java`, met controlegetal). Het moet dus dezelfde Steam-versie zijn.
- **Wat de app maakt** (`Art.java`, `host/art`): verandert er iets aan, dan `Art.VERSION` ophogen; de app maakt het dan na een update een keer opnieuw. `test/art_test.py` controleert de uitkomst.
- **Updaten** (`Updater.java`): bij elke keer openen zegt de app het zelf als er een nieuwe versie is (`UpdateOffer.offerOnceFree`, sinds 1.11), niet na terugkomen uit het spel; het sterretje blijft staan. De app kijkt naar de laatste release van de repository in `release.json`, vergelijkt versie, sha256, pakketnaam en maker (`nl.sasrt.maker` = sha256 van het certificaat), zet het icoon van de speler erin als de nieuwe versie daar een handtekening voor heeft, en laat Android installeren. De repository moet daarvoor openbaar zijn. Is `release-key` kwijt, dan kan niemand meer updaten.
- `GameActivity` draait in een eigen proces (`:game`) en krijgt de instellingen als VAR=waarde.

### Startscherm
- Onderdelen (vensters, knoppen, tabs, pijltjes, balken) zijn de losse stukjes van het spel, zonder eigen kleuren of laagjes. Nagemeten in het spel: venster 60% dekkend, strepen 36%, regels 48 van 720 hoog, tekst in hoofdletters in het midden, de gekozen regel donkerblauw met gloeirand.
- Het logo draait een keer binnen, beeld voor beeld overgenomen van het titelscherm.
- De schuifbalk is altijd op ware grootte, 32 x 451 bij 720 hoog; niets rekt uit.
- Alleen de pijltjes veranderen iets; tikken op een rij toont de uitleg. De twee resetknoppen zijn altijd te zien.
- Laadicoon: de opslaananimatie met de diskette (`SAVING_ICON\SAVING_GROUP`). Tijdens het kopieren kan de gokkast van het laadscherm (`SlotMachine.java`); plekken, rolvolgorde en nastuiteren komen uit het spel, de duur en de winstkans (1 op 4, plus toeval) zijn zelf gekozen.
- Credits: eerst JustMLC en Tyaap, dan de lijst van de pc-versie als tekst (`app/assets/credits.txt`: `>` voor een kopje, tab tussen twee kolommen). Tempo en regelafstand gemeten in `credits.usm`: 120 px/s en 31,46 px bij 720 hoog.
- Muziek: gebeurtenis `Play_00_FE` met schakelaar `FE_Music`: `MainMenu`, `Options` bij Instellingen, de apparaattest en Bestanden, en tijdens het kopieren, tot de app door die met het icoon vervangen is, de hele laadmuziek (`Play_Loading`, 13,7 s; het pc-spel speelt zelf alleen het eerste kwart). Dezelfde geluidsmotor als in het spel.
- **Beeld en muziek komen tegelijk** (`FileCopier`): eerst worden de bestanden voor beide gekopieerd, dan komt het uiterlijk van het spel met de laadmuziek, en pas daarna worden de iOS-knoppen gemaakt. Die zaten er eerst tussen: op de telefoon was de muziek daardoor 5,5 s later dan het beeld. Een .7z of .rar gaat op zijn eigen volgorde; daar kan de muziek later komen.
- **Apparaattest**: Billy Hatcher zonder limiet op High, 8 s wachten vanaf de start, 25 s meten. `FrameRates.at` rekent dat om met de tabel hierboven; "warm" is 1,4 keer zo lang voor de videochip (gemeten) en 1,2 voor de processor (schatting). Hij adviseert alleen.
- Snel opstarten (Algemeen, standaard uit): geeft `SART_SKIPINTRO=1` mee, de schakelaar die Re-Transformed al had (`cStartup.cpp`). Slaat logo's, minimale laadtijd en openingsfilmpje over; het scherm met de rechten blijft staan zolang het spel laadt. In de emulator titelscherm na 6 s; met alles aan duren de logo's al 11 s en het filmpje 91 s.
- Talen: `Words.java`, zes talen; `dev/check_words.py` controleert ze, en of het spel elke letter heeft. Ontbreekt de spraak van een taal, dan is die Engels en zijn de teksten vertaald.
- SAVE LOG op het startscherm (`LogTransfer.java`) zet het log van de laatste start, die daarvoor en de laatste apparaattest (`RunLogs.java`) in één bestand waar de speler wil, voor een melding op GitHub: zonder pc is de map van de app op de meeste toestellen niet te openen. Eronder komen de versie, het toestel, het geheugen en hoe de laatste vijf starts eindigden volgens Android (`getHistoricalProcessExitReasons`), want als Android het spel stopt breekt het log gewoon af.
- REPORT A PROBLEM in het berichtje na SAVE LOG (`ProblemReport.java`) biedt eerst een nieuwere versie aan, vraagt dan of een bekend probleem van deze videochip het is (dan naar dat issue) en opent anders het formulier met telefoon, versie, chip en stuurprogramma ingevuld. De bekende problemen staan in `known_problems.json`, dat de app van `main` op GitHub leest: een wijziging geldt dus na een push meteen voor iedereen, ook zonder nieuwe versie. Verplaats of hernoem het bestand niet, want elke uitgebrachte app zoekt het daar. Bij elk opgelost of nieuw issue dat aan een chip hangt: bijwerken, en `dev/check_words.py` draaien. `device`: stukjes die allemaal in de naam achter `Found device:` in het log staan.
- Save (`SaveFile.java`): `ast_save.bin`, altijd 600064 bytes, dezelfde vorm als op de pc (Steam: `userdata/<nummer>/212480/remote`). Kop: som, versie 2, som van de gegevens, lengte. De vervangen save blijft als `save_before.bin`.

### Beelden per seconde
De launcher biedt 60 aan, elke snellere stand die het scherm zelf heeft (144, 165, 240), en 90, 120 of 144 als die precies in zo'n stand passen (`SettingList.frameRates`). Een tempo dat niet in de Hz past hapert. Standaard 60.

### Alles ontgrendelen
Algemeen, "Unlock everything" (`SART_UNLOCKALL=1`): personages met hun onderdelen, banen, gespiegelde banen, cups, modi, World Tour en de moeilijkheid Expert staan open (`guest/src/UnlockEverything.cpp`, aangeroepen door `cASNProfile` na het laden). Sterren, trofeeen en tijden blijven zoals verdiend. Losse extra's van Steam blijven dicht. Het spel zou de open lijst als verdiend opslaan; daarom krijgt het dan een eigen map `save_unlocked`, de eerste keer een kopie van `save` (`GameActivity.saveFolder`). De echte voortgang blijft zo onaangeraakt.

### Fps-teller
Algemeen, "Show FPS" (`SASRT_SHOWFPS=1`, standaard uit): `FrameCounter.java` toont elke seconde hoeveel beelden het spel tekende (`g_frames`), in de dikke letters van het spel, midden bovenaan. Een eigen, klein laagje over het beeld: het spel tekent er zelf niets voor. In de emulator geen verschil dat boven de ruis uitkomt (twee keer met en twee keer zonder); op een telefoon nog niet gemeten. Niet in de apparaattest.

### Altijd liggend
Telefoon: `sensorLandscape`. Vanaf 600 dp breed (tablet, uitgeklapte vouwtelefoon) negeert Android die vraag; daar vraagt `Lying.java` `FULL_SENSOR` en draait de app zijn beeld zelf een kwartslag.

## Geluid
- De echo las zijn sterkte en vertraging vier bytes te ver in de instellingen van de bank (`reverb.cpp`). Daardoor klonk elke echo op volle sterkte, ook die de bank op -96 dB (uit) heeft staan. De bank van het spel heeft drie RoomVerbs (-20, -21,5 en -96 dB) en twee MatrixReverbs (-40 en -55 dB); die sterktes gelden nu. Nog niet naast een opname van de pc-versie gelegd.
Banken van Wwise versie 72, alle 15.000 objecten precies op maat gelezen. Codecs: ADPCM (0002) en Vorbis met losse codeboeken (ffff), die in het .exe staan.
Hersteld: startte een geluid dat niets te spelen had, en werd datzelfde object binnen dezelfde 10 ms gestopt, dan werd opgeruimd geheugen gelezen. `test/sound_test.py` speelt dat na met de geheugencontrole aan: 5133 keer starten en meteen stoppen.

## Getest, en niet
**In de emulator** (Android 16, x86_64 met ARM64-vertaling, RTX 4060): eerste start met zip + .ipa, map + .ipa en .7z + .ipa in een map, bestanden daarna gelijk aan de pc-versie; verkeerd bestand, .ipa in het pc-vak, archief met verkeerd .exe; update met goed en fout controlegetal en met een verkeerde sleutel; zonder internet; alle filmpjes; menu's, World Tour, Grand Prix, losse race, gedeeld scherm met twee en vier spelers; touch, kantelen en pauzemenu; save inladen, terugzetten en exporteren.
Na het opruimen van de code (24 december 2026) opnieuw, zelfde emulator: van gedeelde naar eigen app met zip + .ipa, daarna de map erbij; apparaattest; bijwerken van 1.0 naar 1.1; race op 20:9, 16:9 en 4:3; Time Attack; pauzemenu met alle pagina's; kantelen; Windows-stand; intro. Alle tests in `test` slagen.
Het vervangen (24 december 2026), zelfde emulator: eerste start met zip + .ipa (133 seconden tot de nieuwe app er staat); schakelaar geweigerd, terugknop, app afgesloten en installeren door Android geweigerd: steeds terug op het installatiescherm; bijwerken van 1.0 naar 1.1 met behoud van icoon en bestanden; iOS-versie 1.1 met race, pauzemenu en opties; .ipa als .zip, in een zip en uitgepakt; nagemaakte .ipa's met een onbekend icoon, ontbrekende bestanden en onleesbare knoppen.
De menu's aan de rand en de iOS-opties (24 december 2026), zelfde emulator op 20:9: titelscherm, hoofdmenu, carrière, World Tour, Grand Prix, Time Attack en losse race met alle keuzeschermen, licentie, eigen spel, gokmachine, introductie, pauze, uitslag en einde van een race en een World Tour-onderdeel; de opties met alle tegels, vanuit het hoofdmenu en de pauze; Windows-stand; hoofdmenu en opties ook op 4:3 en 16:9. Niet gezien, alleen in de tabel gezet: online lobby, het einde van een tijdrit.
**Op een echte telefoon** (Motorola Edge 70 Pro): alle twintig banen, snelheid, warmte en stroom.
**Niet**: de opgeruimde versie op een echte telefoon, Android 11 en 12, een echte tablet, een andere videochip dan Mali op een echt apparaat, een .rar van het spel zelf (wel voorbeelden), en een update vanaf GitHub zelf.
