# Protocol - Traffic monitoring

Contents:
1. General rules
2. List of messages
3. Authentication
4. Client -> server messages
5. Server -> client messages
6. Speed limit calculation
7. Example session
8. Client commands


## 1. General rules

### 1.1 The connection
- transport protocol: TCP
- port: 2728
- each client stays connected until it exits the application

### 1.2 Message format
- plain ASCII text
- one message = one line, ending with '\n' (this is how we know where a message ends, because TCP can join several messages in a single read)
- at most 256 characters per message
- fields are separated by one space
- the first word is the message type, written in capital letters
- only the last field (the free text in news or errors) can contain spaces

### 1.3 Allowed values
- `<user>`: no spaces, at most 32 characters, unique on the server
- `<street>`: no spaces, words are joined with '-' (e.g. Alexandru-Cel-Bun); must exist in streets.txt
- `<number>`: integer >= 1
- `<kmh>`: speed in km/h, between 0 and 250
- `<category>`: weather, sports, fuel
- `<type>`: the incident type; accident, jam, roadwork, police, obstacle

### 1.4 Replies
- the server replies to every client command with OK or ERROR
- exception: the server replies to SPEED with LIMIT
- the server can also send unrequested messages (LIMIT, INCIDENT, NEWS) at any time; the client must not assume that the next line it receives is the reply to its command


## 2. List of messages

Client -> server:

| Message | When it is sent |
|---|---|
| LOGIN <user> <street> <number> | on connecting |
| SPEED <kmh> | automatically, every 60 s |
| MOVE <street> <number> | the driver changes street |
| REPORT <type> <street> <number> | the driver reports an incident |
| SUBSCRIBE <category> | the driver subscribes to news |
| UNSUBSCRIBE <category> | the driver unsubscribes |
| EXIT | the driver exits the application |

Server -> client:

| Message | When it is sent |
|---|---|
| OK <command> | the command succeeded |
| ERROR <code> <text> | the command failed |
| LIMIT <street> <kmh> <reason> | after LOGIN, MOVE, SPEED and when the limit on the street changes |
| INCIDENT <type> <street> <number> <user> | after a REPORT, to all clients |
| NEWS <category> <text> | every 2 minutes and after SUBSCRIBE, only to subscribers |


## 3. Authentication

A client can be in one of two states:

1. not authenticated - right after connecting
   - accepts only LOGIN and EXIT
   - any other command gets: ERROR NOT_AUTHENTICATED
   - receives no unrequested messages from the server
2. authenticated - after a successful LOGIN
   - accepts all commands except LOGIN
   - a second LOGIN gets: ERROR ALREADY_AUTHENTICATED


## 4. Client -> server messages

### 4.1 LOGIN
- format: `LOGIN <user> <street> <number>`
- when: the first message after connecting
- what the server does:
  1. remembers the client (name, street, number, no subscriptions)
  2. replies with OK LOGIN
  3. sends LIMIT for the client's street
- errors: FORMAT, INVALID_VALUE (name too long), USERNAME_TAKEN, UNKNOWN_STREET, ALREADY_AUTHENTICATED

### 4.2 SPEED
- format: `SPEED <kmh>`
- when: automatically, every 60 seconds (the driver does nothing)
- what the server does:
  1. saves the client's speed
  2. checks whether there is a traffic jam on the client's street (see section 6)
  3. replies with LIMIT
- errors: FORMAT, INVALID_VALUE, NOT_AUTHENTICATED
- why the street is not sent too: the server already knows it from LOGIN or MOVE. Otherwise the street in SPEED could differ from the one the server remembers.

### 4.3 MOVE
- format: `MOVE <street> <number>`
- when: the driver changes the street they are on
- what the server does:
  1. updates the client's position
  2. replies with OK MOVE
  3. sends LIMIT for the new street
- errors: FORMAT, UNKNOWN_STREET, NOT_AUTHENTICATED

### 4.4 REPORT
- format: `REPORT <type> <street> <number>`
- when: the driver reports an incident
- what the server does:
  1. replies with OK REPORT to the sender
  2. writes the incident in incidents.log
  3. sends INCIDENT to all authenticated clients (including the one who reported it)
  4. if the limit on that street changes, sends LIMIT to the clients on that street
- errors: FORMAT, INVALID_VALUE (unknown type), UNKNOWN_STREET, NOT_AUTHENTICATED

### 4.5 SUBSCRIBE
- format: `SUBSCRIBE <category>`
- when: the driver wants to receive news from a category
- what the server does:
  1. marks the category for the client
  2. replies with OK SUBSCRIBE <category>
  3. immediately sends the latest 2 news items from that category
- notes: a client can subscribe to several categories, they are independent. If the client was already subscribed, the reply is still OK.
- errors: FORMAT, UNKNOWN_CATEGORY, NOT_AUTHENTICATED

### 4.6 UNSUBSCRIBE
- format: `UNSUBSCRIBE <category>`
- when: the driver no longer wants news from that category
- what the server does:
  1. removes the category from the client
  2. replies with OK UNSUBSCRIBE <category>
- notes: if the client was not subscribed, the reply is still OK
- errors: FORMAT, UNKNOWN_CATEGORY, NOT_AUTHENTICATED

### 4.7 EXIT
- format: `EXIT`
- when: the driver exits the application
- what the server does:
  1. replies with OK EXIT
  2. closes the connection
  3. removes the client from the list
- notes: if the client closes suddenly (read returns 0 on the server), the server does steps 2 and 3


## 5. Server -> client messages

### 5.1 OK
- format: `OK <command>`
- when: the client's command succeeded
- examples: OK LOGIN, OK SUBSCRIBE weather

### 5.2 ERROR
- format: `ERROR <code> <text>`
- when: the client's command failed; the text is an explanation for the user
- codes:

| Code | When it appears |
|---|---|
| UNKNOWN_COMMAND | the first word is not a known command |
| FORMAT | too many/too few fields, or text instead of a number |
| INVALID_VALUE | speed out of range, unknown incident type or a name longer than 32 characters |
| NOT_AUTHENTICATED | command sent before LOGIN |
| ALREADY_AUTHENTICATED | LOGIN sent a second time |
| USERNAME_TAKEN | someone with the same name is already connected |
| UNKNOWN_STREET | the street is not in streets.txt |
| UNKNOWN_CATEGORY | a category other than weather, sports, fuel |

### 5.3 LIMIT
- format: `LIMIT <street> <kmh> <reason>`
- `<reason>`: normal, incident or jam
- when:
  1. after LOGIN and after MOVE
  2. as the reply to every SPEED. Since the client sends its speed every minute, it also gets the limit every minute, without the server needing a separate timer for each client.
  3. unrequested, to all clients on a street, when the limit on that street changes (new incident, expired incident, traffic jam started or cleared)
- what the client does: remembers the limit and warns the driver if they go faster

### 5.4 INCIDENT
- format: `INCIDENT <type> <street> <number> <user>`
- when: right after a correct REPORT
- to whom: all authenticated clients; `<user>` is the one who reported it

### 5.5 NEWS
- format: `NEWS <category> <text>`
- when:
  1. every 2 minutes: one news item (the newest) from each category the client is subscribed to
  2. after SUBSCRIBE: the latest 2 news items from the chosen category
- to whom: only to clients subscribed to that category
- where the news comes from: weather.txt, sports.txt and fuel.txt. The server reads them at startup and every 2 minutes moves on to the next line in each file, as if a new news item had appeared.


## 6. Speed limit calculation

### 6.1 The streets.txt file
Each line has the form: `<street> <normal_limit>`

Example:

    Lapusneanu 50
    Copou 50
    Bd-Independentei 60
    Centura 90

### 6.2 Rules
The server checks in this order and stops at the first rule that matches:

1. active incident on the street -> limit = 30 (or the normal limit, if it is lower)
2. traffic jam: at least 2 clients on the street and the average of their speeds below 10 km/h -> limit = 20 (or the normal limit, if it is lower)
3. otherwise -> the normal limit

An incident expires after 10 minutes.

### 6.3 When it is recalculated
- after REPORT, SPEED and MOVE
- when an incident expires
- when a client exits

If the limit changed, the server sends LIMIT to the clients on that street.


## 7. Example session

C = client, S = server

    C: LOGIN ana Lapusneanu 20
    S: OK LOGIN
    S: LIMIT Lapusneanu 50 normal
    C: SUBSCRIBE weather
    S: OK SUBSCRIBE weather
    S: NEWS weather Iasi: 3 degrees, morning fog
    S: NEWS weather Iasi: 5 degrees, partly cloudy
    C: SPEED 45
    S: LIMIT Lapusneanu 50 normal

    (another client, bogdan, sends REPORT accident Lapusneanu 73)

    S: INCIDENT accident Lapusneanu 73 bogdan
    S: LIMIT Lapusneanu 30 incident

    (after 2 minutes)

    S: NEWS weather Iasi: 4 degrees, strong wind
    C: MOVE Copou 5
    S: OK MOVE
    S: LIMIT Copou 50 normal
    C: REPORT meteorite Copou 5
    S: ERROR INVALID_VALUE unknown incident type
    C: EXIT
    S: OK EXIT


## 8. Client commands

This is not part of the protocol, it is only what the driver types in the terminal.

### 8.1 Starting
The data for LOGIN is given as arguments:

    ./client <ip> <port> <user> <street> <number>

### 8.2 Commands
They are written in lowercase, and the client sends the matching message:

| Command | What it sends |
|---|---|
| report <type> <street> <number> | REPORT |
| move <street> <number> | MOVE |
| subscribe <category> | SUBSCRIBE |
| unsubscribe <category> | UNSUBSCRIBE |
| speed <kmh> | nothing right away; changes the speed that will be sent with the next automatic SPEED |
| exit | EXIT |

### 8.3 Display
What comes from the server is displayed in a friendlier way. For example "LIMIT Lapusneanu 30 incident" is shown as "The speed limit on Lapusneanu is at most 30 km/h (incident)".
