# Seriennummer-Verwaltung für die Schule

**Relational (SQL) vs. NoSQL – eine Gegenüberstellung**

---

## 1. Worum geht es?

- Alle Geräte der Schule (PCs, Monitore, Beamer, RAM, …) bekommen einen Eintrag.
- Die Seriennummer wird mit einem **Barcode-Scanner** eingelesen.
- Die gleichen Daten werden **zweimal** gespeichert:
  - in **PostgreSQL** (relational, Tabellen)
  - in **MongoDB** (NoSQL, Dokumente)
- Danach stellen wir beiden Datenbanken die gleichen Fragen und vergleichen sie.

---

## 2. Wie funktioniert der Scanner?

Ein USB-Scanner verhält sich wie eine **Tastatur**. Er tippt die Seriennummer ein und drückt danach **Enter**.

```
Scanner ──► Eingabefeld (Web-Formular) ──► Enter ──► Programm
                                                     ├─ Gerät gefunden → anzeigen / Raum ändern
                                                     ├─ nicht gefunden → neu anlegen
                                                     └─ immer: Eintrag ins Scan-Log
```

Man braucht keinen Treiber und keine besondere Software.

---

## 3. Relational: PostgreSQL

**Idee:** Daten auf mehrere Tabellen verteilt, verbunden über Schlüssel.

```
raum ──< geraet >── geraet_typ
           │  ▲
           │  └── parent_id (RAM steckt in PC)
           └──< scan_log
```

```sql
CREATE TABLE raum (
  raum_id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  name    TEXT NOT NULL UNIQUE                 -- z.B. 'R104'
);

CREATE TABLE geraet_typ (
  typ_id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  name   TEXT NOT NULL UNIQUE                  -- PC, Monitor, RAM, Beamer
);

CREATE TABLE geraet (
  geraet_id    BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  seriennummer TEXT NOT NULL UNIQUE,           -- kommt vom Scanner
  typ_id       BIGINT NOT NULL REFERENCES geraet_typ(typ_id),
  hersteller   TEXT NOT NULL,
  modell       TEXT NOT NULL,
  raum_id      BIGINT REFERENCES raum(raum_id) ON DELETE SET NULL,
  parent_id    BIGINT REFERENCES geraet(geraet_id) ON DELETE SET NULL,
  status       TEXT NOT NULL DEFAULT 'aktiv'
               CHECK (status IN ('aktiv','defekt','ausgemustert')),
  angelegt_am  TIMESTAMPTZ NOT NULL DEFAULT now()
);
CREATE INDEX ON geraet (typ_id);
CREATE INDEX ON geraet (raum_id);    -- Postgres legt FK-Indizes nicht selbst an
CREATE INDEX ON geraet (parent_id);

CREATE TABLE scan_log (
  scan_id     BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
  geraet_id   BIGINT NOT NULL REFERENCES geraet(geraet_id) ON DELETE CASCADE,
  raum_id     BIGINT REFERENCES raum(raum_id),
  gescannt_am TIMESTAMPTZ NOT NULL DEFAULT now(),
  benutzer    TEXT NOT NULL
);
CREATE INDEX ON scan_log (geraet_id, gescannt_am);
```

**Scan speichern (anlegen oder Raum ändern, ein Befehl):**

```sql
INSERT INTO geraet (seriennummer, typ_id, hersteller, modell, raum_id)
VALUES ($1, $2, $3, $4, $5)
ON CONFLICT (seriennummer) DO UPDATE SET raum_id = EXCLUDED.raum_id
RETURNING geraet_id;
```

---

## 4. NoSQL: MongoDB

**Idee:** Ein Gerät = ein Dokument. Die Bauteile stecken direkt darin. Jeder Gerätetyp darf andere Felder haben.

```js
// Collection: geraete
{
  seriennummer: "5CD1234XYZ",
  typ: "PC",
  hersteller: "HP",
  modell: "ProDesk 400 G7",
  raum: "R104",
  status: "aktiv",
  specs: { cpu: "i5-10500", ram_gb: 16, ssd_gb: 512 },   // frei wählbar
  komponenten: [
    { seriennummer: "RAM-88A1", typ: "RAM", groesse_gb: 8 },
    { seriennummer: "RAM-88A2", typ: "RAM", groesse_gb: 8 }
  ],
  angelegt_am: ISODate()
}
```

```js
db.geraete.createIndex({ seriennummer: 1 }, { unique: true });
db.geraete.createIndex({ "komponenten.seriennummer": 1 });
db.geraete.createIndex({ raum: 1, typ: 1 });

// Scan speichern (Upsert)
db.geraete.updateOne(
  { seriennummer: sn },
  { $set: { raum: "R104" }, $setOnInsert: { angelegt_am: new Date() } },
  { upsert: true }
);

// Scan-Log in eigener Collection (sonst wächst das Dokument endlos)
db.scans.insertOne({ seriennummer: sn, raum: "R104", ts: new Date(), benutzer: "lehrer1" });
```

---

## 5. Gegenüberstellung

### Gleiche Frage – zwei Antworten

| Frage | PostgreSQL | MongoDB |
|---|---|---|
| Wo ist Gerät mit SN X? | `WHERE seriennummer = $1` | `find({ seriennummer })` |
| Alle PCs in Raum R104 | JOIN über `raum` + `geraet_typ` | `find({ raum: "R104", typ: "PC" })` – kein Join |
| In welchem PC steckt RAM-88A2? | über `parent_id` | `find({ "komponenten.seriennummer": … })` |
| RAM in anderen PC umbauen | 1× `UPDATE parent_id` | `$pull` + `$push` in 2 Dokumenten → Transaktion nötig |
| Neuer Gerätetyp mit neuen Feldern | neue Spalte / Tabelle (oder JSONB) | Feld einfach mitspeichern |
| Doppelte Seriennummer verhindern | `UNIQUE` – immer sicher | Unique-Index, sicher nur auf oberster Ebene |

### Stärken und Schwächen

| | Relational (SQL) | NoSQL (Dokumente) |
|---|---|---|
| **Struktur** | fest (Schema) | flexibel |
| **Beziehungen** | sehr gut (Fremdschlüssel, JOIN) | schwach (eingebettet oder manuell) |
| **Datensicherheit** | stark (Constraints, Transaktionen) | schwächer, muss das Programm prüfen |
| **Lesen eines Geräts** | mehrere Tabellen | ein Dokument, schnell |
| **Änderungen am Aufbau** | Migration nötig | einfach |
| **Passt gut für** | Inventar, Umzüge, Auswertungen | Geräte mit sehr unterschiedlichen Daten |

### Fazit

- **SQL** ist die bessere Wahl, wenn Beziehungen und Korrektheit wichtig sind. Bei einer Inventarliste ist das meistens so.
- **NoSQL** ist praktisch, wenn jedes Gerät andere Daten hat und meist nur ganze Geräte gelesen werden.
- **Mittelweg:** PostgreSQL mit einer Spalte `specs JSONB`. Damit hat man beides in einer Datenbank.

---

## 6. Umsetzung in 3 Schritten

1. **Datenbanken starten** mit `docker compose`: `postgres:17` und `mongo:8`.
2. **Kleines Programm** (z.B. Python mit Flask/FastAPI): ein Eingabefeld. Nach Enter wird der Scan in **beide** Datenbanken geschrieben.
3. **Vergleichen:** Die 6 Fragen aus Abschnitt 5 an beide Datenbanken stellen. Dann Code-Länge, Aufwand und Geschwindigkeit notieren.

---

## 7. Achtung

- **Umbau in MongoDB:** Ohne Transaktion kann ein Bauteil kurz in zwei PCs gleichzeitig stehen.
- **Seriennummern sind nicht eindeutig über Hersteller hinweg.** Wenn das vorkommt, den Schlüssel `UNIQUE (hersteller, seriennummer)` nutzen.
- **Datenschutz:** Im Scan-Log nur Kürzel speichern, keine vollen Namen von Schülern.
