# traffic-monitoring

A client/server traffic monitoring system written in C, using TCP sockets, `select()` and SQLite.

Drivers connect to a central server, which tells each of them the speed limit on their street, warns them when they drive too fast and passes on the incidents reported by other drivers. The client sends the car's speed automatically every minute, so the server can detect traffic jams and lower the limit on that street. Drivers can also subscribe to weather, sports and fuel price news.

Built as the project for the Computer Networks course (topic proposed by Aumovio).

## Features

- **Many drivers at once:** one server process handles all the clients with `select()`, without threads.
- **Automatic speed updates:** after login, the client sends `SPEED` every 60 seconds on its own.
- **Speed limits per street,** recomputed whenever something changes:
  - `incident`: an incident was reported on the street in the last 10 minutes, so the limit is 30 km/h
  - `jam`: at least 2 drivers on the street and the average of their speeds is below 10 km/h, so the limit is 20 km/h
  - `normal`: the street's own limit, from the database
- **Speeding warnings:** the server sends `WARNING SPEEDING` when a driver's last speed is above the limit.
- **Incident reports:** a driver reports an incident, the server saves it in SQLite and sends it to every driver. Drivers who log in later still get the incidents that are active.
- **News subscriptions:** weather, sports and fuel prices, sent only to the drivers who subscribed. Every 2 minutes, each category moves on to its next news item.
- **Stale speeds are forgotten:** if a driver sends no speed for 150 seconds, the server stops counting it when it looks for traffic jams.

## Building

You need `gcc`, `make` and the SQLite development library. On Debian or Ubuntu:

```
sudo apt install build-essential libsqlite3-dev
```

Then, from the project folder:

```
make
```

This creates `bin/server` and `bin/client`.

## Running

Start the server **from the project folder**, because it reads `sql/schema.sql` and `sql/seed.sql` at startup and creates `traffic.db` in the current folder:

```
./bin/server
```

The server listens on port 2728. In other terminals, start one client for each driver:

```
./bin/client 127.0.0.1 2728
```

## Client commands

Type them in the client, one per line.

| Command | What it does |
|---|---|
| `LOGIN <user> <street> <number>` | logs in as a driver at an address |
| `SPEED <kmh>` | sends your speed now and makes it the speed sent automatically from then on (0 to 250) |
| `MOVE <street> <number>` | moves to another address |
| `REPORT <type> <street> <number>` | reports an incident: `accident`, `jam`, `roadwork`, `police` or `obstacle` |
| `SUBSCRIBE <category>` | subscribes to `weather`, `sports` or `fuel` |
| `UNSUBSCRIBE <category>` | stops the news from a category |
| `EXIT` | disconnects |

Streets: `Lapusneanu`, `Copou`, `Bd-Independentei`, `Stefan-Cel-Mare`, `Alexandru-Cel-Bun`, `Pacurari`, `Centura`. A street name is a single word, so multi-word names use hyphens. The list is in `sql/seed.sql`.

## Server messages

| Message | When |
|---|---|
| `OK <command>` | the command was accepted |
| `ERROR <code> <text>` | the command was rejected, for example `UNKNOWN_STREET` or `NOT_AUTHENTICATED` |
| `LIMIT <street> <kmh> <reason>` | after `LOGIN`, `MOVE` and `SPEED`, and whenever the limit on your street changes |
| `WARNING SPEEDING <speed> <limit>` | right after a `LIMIT`, if your speed is above it |
| `INCIDENT <type> <street> <number> <user>` | to everyone, when someone reports an incident; at login, for the incidents still active |
| `NEWS <category> <text>` | to the subscribers of that category |

Every message is one line of text, at most 256 characters, ending in `\n`. The server can send `LIMIT`, `INCIDENT` and `NEWS` at any moment, not only as a reply.

## Example

Two drivers: `ana` drives on Lapusneanu, and `bob`, who is on Copou, reports an accident on Lapusneanu. This is what `ana` sees; the lines without a prefix are the ones she typed:

```
[client] Connected to the server.
LOGIN ana Lapusneanu 73
[server] OK LOGIN
[client] Sent automatically: SPEED 50
[server] LIMIT Lapusneanu 50 normal
[server] LIMIT Lapusneanu 50 normal
SUBSCRIBE weather
[server] OK SUBSCRIBE weather
[server] NEWS weather Cer senin in Iasi, maxima de 12 grade
[server] NEWS weather Ceata densa pe Centura dimineata, vizibilitate sub 100 m
[server] INCIDENT accident Lapusneanu 73 bob
[server] LIMIT Lapusneanu 30 incident
[server] WARNING SPEEDING 50 30
SPEED 45
[client] The automatic speed is now 45 km/h.
[server] LIMIT Lapusneanu 30 incident
[server] WARNING SPEEDING 45 30
MOVE Copou 12
[server] OK MOVE
[server] LIMIT Copou 50 normal
EXIT
[server] OK EXIT
[client] The server closed the connection.
```

## Project structure

```
client/client.c       the client: reads commands from the keyboard, prints server messages, sends the speed every minute
common/protocol.*     constants and lists shared by the server and the client (port, limits, categories, incident types)
common/line_io.*      reading and sending messages line by line over a socket
server/server.c       the main loop: accepts clients, reads from them with select(), runs the timer every second
server/sessions.*     what the server knows about each connected driver (name, street, speed, subscriptions)
server/parser.*       splits a line into words and checks the arguments
server/handlers.*     one function for each command
server/messages.*     builds and sends the messages to one driver, to a street or to everyone
server/speed_limit.*  decides the limit on a street (incident, jam or normal)
server/news.*         the news rotation
server/db.*           every SQLite query
sql/schema.sql        the tables: streets, incidents, news
sql/seed.sql          the streets with their normal limits and the news
```
