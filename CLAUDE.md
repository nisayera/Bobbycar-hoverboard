# Regeln für dieses Repository

## Erste Regel: keine Geheimnisse, keine persönlichen Daten
Dieses Repository ist öffentlich. Hier landet **niemals**:
- Passwörter, API-Keys, Tokens, Zugangsdaten jeder Art
- persönliche Informationen: Namen, Benutzernamen, Wohnorte, Adressen, E-Mail-Adressen, Telefonnummern, persönliche Dateipfade (z. B. `/Users/<name>/...`), Kontodaten
- Laufzeitdateien der Bridge (`session.log`, `status.json`, `inbox/`, `claude_message.txt`)

Vor jedem Commit prüfen: `sh tools/check-privacy.sh`. Pfade immer allgemein schreiben (`~/Downloads/...`, `<Pfad zur Datei>`).
