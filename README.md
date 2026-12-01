# ESP32-S3 · Lumini

Control local pentru banda WS2812B printr-o pagina web stocata pe ESP32. Nu necesita internet, cloud sau incarcarea separata a unui sistem de fisiere.

## Prima conectare

1. Conecteaza telefonul la reteaua **ESP32-Lumini-XXXX** (sufixul identifica placa).
2. Parola AP: **lumini2026**.
3. Deschide explicit **http://192.168.4.1/** daca pagina de configurare nu apare automat. Telefonul poate avertiza ca reteaua nu are internet; alege sa ramai conectat.
4. In Conectivitate, apasa **Cauta retele**, alege reteaua de **2,4 GHz**, introdu parola si apasa **Conecteaza si salveaza**. Poti introduce manual si SSID-ul unei retele ascunse.
5. Dupa conectare, interfata afiseaza IP-ul primit de la router. Conecteaza telefonul la aceeasi retea si foloseste adresa respectiva sau **http://esp32-lumini.local/** (daca dispozitivul accepta mDNS).

AP-ul ramane disponibil la 192.168.4.1 si atunci cand conexiunea la router nu reuseste. La asocierea cu routerul, AP-ul poate schimba canalul; reconecteaza telefonul daca pierde temporar legatura. Datele unei retele noi sunt salvate numai dupa asociere si obtinerea IP-ului. O parola gresita nu sterge reteaua salvata anterior. Daca exista o retea salvata, placa reincearca automat conectarea la ea. Butonul **Sterge reteaua salvata** elimina datele Wi-Fi, fara a sterge setarile de lumina.

## Controlul luminii

- Pornire/stingere si luminozitate 0–100%.
- Efecte: curcubeu, cometa, confetti, teatru, respiratie, foc, lumina constanta, umplere progresiva si un LED pe rand.
- Selector de culoare, cod HEX si culori rapide. Curcubeul si focul au palete proprii; alegerea unei culori in aceste moduri trece la lumina constanta.
- Pentru celelalte efecte, comutatorul **Culoare aleasa** selecteaza intre culoarea personala si paleta automata. Lumina constanta foloseste intotdeauna culoarea selectata.
- Ciclare automata la fiecare 10 secunde. Selectarea manuala a unui efect sau a unei culori opreste ciclarea.
- Setarile se salveaza dupa aproximativ o secunda fara alte modificari si se restaureaza la repornire. Asteapta doua secunde dupa ultima modificare inainte de a deconecta alimentarea. Ciclarea automata nu scrie in flash la fiecare schimbare de efect.

## Hardware si configuratie

Configuratia curenta din proiect a fost pastrata: **75 LED-uri**, GPIO5, ordine GRB, limita software estimata **3000 mA**, luminozitate initiala 80/255. Valorile hardware sunt in `include/light_controller.h`. Setarile salvate au prioritate fata de valorile initiale de lumina.

Banda se alimenteaza direct din sursa externa de **5 V / 5 A**. GND-ul sursei, GND-ul benzii si GND-ul ESP32 trebuie unite. Datele intra la DIN, printr-un convertor logic 3,3 V → 5 V potrivit si o rezistenta de 330–470 ohmi. Alimentarea benzii nu se trece prin placa ESP32.

Programul serial anterior este pastrat in `examples/strip_serial/main.cpp`, iar cel pentru matrice in `examples/matrix_5x5/main.cpp`.

## LED-ul RGB de stare

- Verde: conectat la Wi-Fi.
- Rosu: conectare esuata, conexiune pierduta sau AP indisponibil.
- Albastru: configurare prin AP; albastru intermitent in timpul conectarii.
- Galben timp de 1,5 secunde: confirmarea pornirii benzii, apoi revine la starea Wi-Fi. Eroarea rosie are prioritate.

Pinul integrat este configurat prin `-DSTATUS_LED_PIN=48` in `platformio.ini`. Pentru o placa DevKitC-1 v1.1 cu RGB pe GPIO38, foloseste valoarea 38.

Banda si LED-ul integrat folosesc acelasi driver FastLED pentru a evita conflictele RMT. Luminozitatea benzii se aplica separat, inaintea trimiterii datelor; LED-ul de stare ramane vizibil si cand banda este stinsa sau are luminozitate zero. Limita software de putere se aplica iesirilor impreuna.

## Compilare si incarcare

Din acest folder:

```sh
pio run
pio run --target upload
pio device monitor
```

Portul configurat este `/dev/ttyACM0`. AP-ul, parola AP si adresele sunt afisate si in Serial Monitor la 115200 baud. Comenzi seriale: `0`–`8` efect, `a` ciclare automata, `+`/`-` luminozitate, `s` stingere, `i` afisarea starii, `h` ajutor.

## Structura si verificare

- `src/main.cpp`: motorul de efecte si controlul serial.
- `src/web_control.cpp`: HTTP, portal DNS, scanare/conectare Wi-Fi, validarea cererilor si salvarea in Preferences/NVS.
- `include/web_ui.h`: pagina HTML/CSS/JavaScript integrata in firmware.
- `test/web_ui.spec.cjs`: verificari in browser pentru pagina integrata, folosind un API simulat. Aceste verificari nu inlocuiesc testarea radio pe placa.

Testul web necesita Node, Playwright si Google Chrome. Instalare izolata si rulare:

```sh
npm install --prefix /tmp/esp32-web-qa playwright --no-audit --no-fund
PLAYWRIGHT_MODULE=/tmp/esp32-web-qa/node_modules/playwright node test/web_ui.spec.cjs
```

Pagina foloseste numai resurse locale. Parolele Wi-Fi nu sunt returnate de API si nu sunt scrise in jurnal. Accesul este local, prin AP-ul protejat de parola sau prin reteaua Wi-Fi configurata; interfata HTTP nu are autentificare separata.
