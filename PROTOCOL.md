# Protocol - Monitorizarea traficului

Cuprins:
1. Reguli generale
2. Lista mesajelor
3. Autentificare
4. Mesaje client -> server
5. Mesaje server -> client
6. Calculul limitei de viteza
7. Exemplu de sesiune
8. Comenzile din client


## 1. Reguli generale

### 1.1 Conexiunea
- protocol de transport: TCP
- port: 2728
- fiecare client ramane conectat pana iese din aplicatie

### 1.2 Formatul mesajelor
- text simplu, fara diacritice
- un mesaj = o linie, terminata cu '\n' (asa stim unde se termina un mesaj, pentru ca TCP poate lipi mai multe mesaje intr-un singur read)
- maxim 256 de caractere pe mesaj
- campurile sunt separate printr-un spatiu
- primul cuvant e tipul mesajului, scris cu litere mari
- doar ultimul camp (textul liber de la stiri sau erori) poate contine spatii

### 1.3 Valori permise
- `<user>`: fara spatii, maxim 32 de caractere, unic pe server
- `<strada>`: fara spatii, cuvintele se leaga cu '-' (ex: Alexandru-Cel-Bun); trebuie sa existe in strazi.txt
- `<numar>`: numar intreg >= 1
- `<kmh>`: viteza in km/h, intre 0 si 250
- `<categorie>`: vreme, sport, peco
- `<tip>`: tipul incidentului; accident, blocaj, lucrari, politie, obstacol

### 1.4 Raspunsuri
- la fiecare comanda a clientului, serverul raspunde cu OK sau EROARE
- exceptie: la VITEZA serverul raspunde cu LIMITA
- serverul poate trimite si mesaje necerute (LIMITA, INCIDENT, STIRE), in orice moment; clientul nu trebuie sa presupuna ca urmatoarea linie primita e raspunsul la comanda lui


## 2. Lista mesajelor

Client -> server:

| Mesaj | Cand se trimite |
|---|---|
| LOGIN <user> <strada> <numar> | la conectare |
| VITEZA <kmh> | automat, la fiecare 60 s |
| MUTA <strada> <numar> | soferul schimba strada |
| RAPORT <tip> <strada> <numar> | soferul anunta un incident |
| ABONARE <categorie> | soferul se aboneaza la stiri |
| DEZABONARE <categorie> | soferul se dezaboneaza |
| IESIRE | soferul iese din aplicatie |

Server -> client:

| Mesaj | Cand se trimite |
|---|---|
| OK <comanda> | comanda a reusit |
| EROARE <cod> <text> | comanda nu a reusit |
| LIMITA <strada> <kmh> <motiv> | dupa LOGIN, MUTA, VITEZA si cand se schimba limita pe strada |
| INCIDENT <tip> <strada> <numar> <user> | dupa un RAPORT, la toti clientii |
| STIRE <categorie> <text> | la fiecare 2 minute si dupa ABONARE, doar abonatilor |


## 3. Autentificare

Un client poate fi in doua stari:

1. neautentificat - imediat dupa conectare
   - accepta doar LOGIN si IESIRE
   - la orice alta comanda: EROARE NEAUTENTIFICAT
   - nu primeste mesaje necerute de la server
2. autentificat - dupa un LOGIN reusit
   - accepta toate comenzile in afara de LOGIN
   - la un al doilea LOGIN: EROARE DEJA_AUTENTIFICAT


## 4. Mesaje client -> server

### 4.1 LOGIN
- format: `LOGIN <user> <strada> <numar>`
- cand: primul mesaj dupa conectare
- ce face serverul:
  1. retine clientul (nume, strada, numar, fara abonamente)
  2. raspunde cu OK LOGIN
  3. trimite LIMITA pentru strada clientului
- erori: FORMAT, VALOARE_INVALIDA (nume prea lung), USER_OCUPAT, STRADA_NECUNOSCUTA, DEJA_AUTENTIFICAT

### 4.2 VITEZA
- format: `VITEZA <kmh>`
- cand: automat, la fiecare 60 de secunde (soferul nu face nimic)
- ce face serverul:
  1. salveaza viteza clientului
  2. verifica daca e blocaj pe strada clientului (vezi sectiunea 6)
  3. raspunde cu LIMITA
- erori: FORMAT, VALOARE_INVALIDA, NEAUTENTIFICAT
- de ce nu trimit si strada: serverul o stie deja de la LOGIN sau MUTA. Altfel ar putea aparea situatia in care strada din VITEZA nu se potriveste cu cea retinuta de server.

### 4.3 MUTA
- format: `MUTA <strada> <numar>`
- cand: soferul schimba strada pe care se afla
- ce face serverul:
  1. actualizeaza pozitia clientului
  2. raspunde cu OK MUTA
  3. trimite LIMITA pentru noua strada
- erori: FORMAT, STRADA_NECUNOSCUTA, NEAUTENTIFICAT

### 4.4 RAPORT
- format: `RAPORT <tip> <strada> <numar>`
- cand: soferul anunta un incident
- ce face serverul:
  1. raspunde cu OK RAPORT celui care a trimis
  2. scrie incidentul in incidente.log
  3. trimite INCIDENT la toti clientii autentificati (inclusiv celui care l-a raportat)
  4. daca se schimba limita pe strada respectiva, trimite LIMITA clientilor de pe strada aceea
- erori: FORMAT, VALOARE_INVALIDA (tip necunoscut), STRADA_NECUNOSCUTA, NEAUTENTIFICAT

### 4.5 ABONARE
- format: `ABONARE <categorie>`
- cand: soferul vrea sa primeasca stiri dintr-o categorie
- ce face serverul:
  1. marcheaza categoria pentru client
  2. raspunde cu OK ABONARE <categorie>
  3. trimite imediat ultimele 2 stiri din categoria respectiva
- observatii: un client se poate abona la mai multe categorii, sunt independente. Daca era deja abonat, raspunsul e tot OK.
- erori: FORMAT, CATEGORIE_NECUNOSCUTA, NEAUTENTIFICAT

### 4.6 DEZABONARE
- format: `DEZABONARE <categorie>`
- cand: soferul nu mai vrea stiri din categoria respectiva
- ce face serverul:
  1. scoate categoria de la client
  2. raspunde cu OK DEZABONARE <categorie>
- observatii: daca nu era abonat, raspunsul e tot OK
- erori: FORMAT, CATEGORIE_NECUNOSCUTA, NEAUTENTIFICAT

### 4.7 IESIRE
- format: `IESIRE`
- cand: soferul iese din aplicatie
- ce face serverul:
  1. raspunde cu OK IESIRE
  2. inchide conexiunea
  3. sterge clientul din lista
- observatii: daca clientul se inchide brusc (read intoarce 0 pe server), serverul face pasii 2 si 3


## 5. Mesaje server -> client

### 5.1 OK
- format: `OK <comanda>`
- cand: comanda clientului a reusit
- exemple: OK LOGIN, OK ABONARE vreme

### 5.2 EROARE
- format: `EROARE <cod> <text>`
- cand: comanda clientului nu a reusit; textul e o explicatie pentru utilizator
- coduri:

| Cod | Cand apare |
|---|---|
| COMANDA_NECUNOSCUTA | primul cuvant nu e o comanda cunoscuta |
| FORMAT | prea multe/prea putine campuri, sau text in loc de numar |
| VALOARE_INVALIDA | viteza in afara intervalului, tip de incident necunoscut sau nume mai lung de 32 de caractere |
| NEAUTENTIFICAT | comanda trimisa inainte de LOGIN |
| DEJA_AUTENTIFICAT | LOGIN trimis a doua oara |
| USER_OCUPAT | mai e conectat cineva cu acelasi nume |
| STRADA_NECUNOSCUTA | strada nu e in strazi.txt |
| CATEGORIE_NECUNOSCUTA | alta categorie decat vreme, sport, peco |

### 5.3 LIMITA
- format: `LIMITA <strada> <kmh> <motiv>`
- `<motiv>`: normal, incident sau blocaj
- cand:
  1. dupa LOGIN si dupa MUTA
  2. ca raspuns la fiecare VITEZA. Cum clientul trimite viteza la fiecare minut, primeste si limita la fiecare minut, fara sa am nevoie de un timer separat pe server pentru fiecare client.
  3. fara sa fie cerut, tuturor clientilor de pe o strada, atunci cand limita pe strada aceea se schimba (incident nou, incident expirat, blocaj aparut sau disparut)
- ce face clientul: tine minte limita si il avertizeaza pe sofer daca merge mai repede

### 5.4 INCIDENT
- format: `INCIDENT <tip> <strada> <numar> <user>`
- cand: imediat dupa un RAPORT corect
- cui: tuturor clientilor autentificati; `<user>` e cel care a raportat

### 5.5 STIRE
- format: `STIRE <categorie> <text>`
- cand:
  1. la fiecare 2 minute: cate o stire (cea mai noua) din fiecare categorie la care e abonat clientul
  2. dupa ABONARE: ultimele 2 stiri din categoria aleasa
- cui: doar clientilor abonati la categoria respectiva
- de unde vin stirile: din vreme.txt, sport.txt si peco.txt. Serverul le citeste la pornire si la fiecare 2 minute trece la urmatoarea linie din fiecare fisier, ca si cum ar fi aparut o stire noua.


## 6. Calculul limitei de viteza

### 6.1 Fisierul strazi.txt
Fiecare linie are forma: `<strada> <limita_normala>`

Exemplu:

    Lapusneanu 50
    Copou 50
    Bd-Independentei 60
    Centura 90

### 6.2 Reguli
Serverul verifica in ordinea asta si se opreste la prima regula care se potriveste:

1. incident activ pe strada -> limita = 30 (sau limita normala, daca e mai mica)
2. blocaj: cel putin 2 clienti pe strada si media vitezelor lor sub 10 km/h -> limita = 20 (sau limita normala, daca e mai mica)
3. altfel -> limita normala

Un incident expira dupa 10 minute.

### 6.3 Cand se recalculeaza
- dupa RAPORT, VITEZA si MUTA
- cand expira un incident
- cand iese un client

Daca limita s-a schimbat, serverul trimite LIMITA clientilor de pe strada respectiva.


## 7. Exemplu de sesiune

C = client, S = server

    C: LOGIN ana Lapusneanu 20
    S: OK LOGIN
    S: LIMITA Lapusneanu 50 normal
    C: ABONARE vreme
    S: OK ABONARE vreme
    S: STIRE vreme Iasi: 3 grade, ceata dimineata
    S: STIRE vreme Iasi: 5 grade, cer partial noros
    C: VITEZA 45
    S: LIMITA Lapusneanu 50 normal

    (alt client, bogdan, trimite RAPORT accident Lapusneanu 73)

    S: INCIDENT accident Lapusneanu 73 bogdan
    S: LIMITA Lapusneanu 30 incident

    (dupa 2 minute)

    S: STIRE vreme Iasi: 4 grade, vant puternic
    C: MUTA Copou 5
    S: OK MUTA
    S: LIMITA Copou 50 normal
    C: RAPORT meteorit Copou 5
    S: EROARE VALOARE_INVALIDA tip de incident necunoscut
    C: IESIRE
    S: OK IESIRE


## 8. Comenzile din client

Asta nu tine de protocol, e doar ce scrie soferul in terminal.

### 8.1 Pornire
Datele pentru LOGIN se dau ca argumente:

    ./client <ip> <port> <user> <strada> <numar>

### 8.2 Comenzi
Se scriu cu litere mici, iar clientul trimite mesajul corespunzator:

| Comanda | Ce trimite |
|---|---|
| raport <tip> <strada> <numar> | RAPORT |
| muta <strada> <numar> | MUTA |
| abonare <categorie> | ABONARE |
| dezabonare <categorie> | DEZABONARE |
| viteza <kmh> | nimic acum; schimba viteza care va fi trimisa la urmatorul VITEZA automat |
| iesire | IESIRE |

### 8.3 Afisare
Ce vine de la server se afiseaza mai frumos. De exemplu "LIMITA Lapusneanu 30 incident" apare ca "Limita de viteza pe Lapusneanu este de max 30 km/h (incident)".
