#!/bin/sh
# Sucht vor dem Commit nach typischen Geheimnissen und persoenlichen Pfaden.
# Ergaenze PRIVATE_WORDS lokal (nicht committen!) per Umgebungsvariable, z. B.:
#   PRIVATE_WORDS='vorname|nachname|ort' sh tools/check-privacy.sh
cd "$(dirname "$0")/.." || exit 1
# Zuweisungen wie password = "..." / passwort: "..." / secret="..." (das blosse Wort ist erlaubt)
pat='/Users/[a-z]|/home/[a-z]+/|(password|passwort|passwd|pwd|secret|api[_-]?key|token)[A-Za-z_]*[[:space:]]*[:=][[:space:]]*["'\''][^"'\'' ]{4,}|BEGIN [A-Z ]*PRIVATE KEY|gh[pousr]_[A-Za-z0-9]{20,}|AKIA[0-9A-Z]{16}'
[ -n "$PRIVATE_WORDS" ] && pat="$pat|$PRIVATE_WORDS"
if git ls-files -z | xargs -0 grep -nIiE "$pat" -- 2>/dev/null | grep -v 'tools/check-privacy.sh' | grep -v 'CLAUDE.md'; then
  echo "\n!! Moegliche persoenliche Daten/Geheimnisse gefunden. Bitte entfernen." ; exit 1
fi
echo "ok: nichts gefunden"
