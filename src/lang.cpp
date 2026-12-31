// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// User interface languages. Placeholders: {0}, {1}, ...

#include <windows.h>
#include "lang.h"

namespace {

struct Entry { const wchar_t * t[L_COUNT]; };

// Order: German, English, French, Spanish, Italian, Dutch, Polish
const Entry table[S_COUNT] = {
  /* S_APPDESC */ {{ L"Laufwerksinformationen und S.M.A.R.T.-Werte auf einen Blick",
    L"Drive information and S.M.A.R.T. status at a glance",
    L"Informations sur les disques et état S.M.A.R.T. en un coup d'œil",
    L"Información de unidades y estado S.M.A.R.T. de un vistazo",
    L"Informazioni sulle unità e stato S.M.A.R.T. a colpo d'occhio",
    L"Schijfinformatie en S.M.A.R.T.-status in één oogopslag",
    L"Informacje o dyskach i stan S.M.A.R.T. w skrócie" }},

  /* S_REFRESH */ {{ L"Aktualisieren", L"Refresh", L"Actualiser", L"Actualizar", L"Aggiorna", L"Vernieuwen", L"Odśwież" }},
  /* S_SAVE */ {{ L"Speichern", L"Save", L"Enregistrer", L"Guardar", L"Salva", L"Opslaan", L"Zapisz" }},
  /* S_SELFTEST */ {{ L"Selbsttest", L"Self-test", L"Autotest", L"Autoprueba", L"Autotest", L"Zelftest", L"Autotest" }},
  /* S_LANGUAGE */ {{ L"Sprache", L"Language", L"Langue", L"Idioma", L"Lingua", L"Taal", L"Język" }},
  /* S_ABOUT */ {{ L"Info", L"About", L"À propos", L"Acerca de", L"Info", L"Info", L"O programie" }},
  /* S_SAVE_HTML */ {{ L"HTML-Bericht…", L"HTML report…", L"Rapport HTML…", L"Informe HTML…", L"Report HTML…", L"HTML-rapport…", L"Raport HTML…" }},
  /* S_SAVE_TEXT */ {{ L"Textdatei (smartctl -x)…", L"Text file (smartctl -x)…", L"Fichier texte (smartctl -x)…", L"Archivo de texto (smartctl -x)…", L"File di testo (smartctl -x)…", L"Tekstbestand (smartctl -x)…", L"Plik tekstowy (smartctl -x)…" }},
  /* S_SAVE_JSON */ {{ L"JSON-Datei…", L"JSON file…", L"Fichier JSON…", L"Archivo JSON…", L"File JSON…", L"JSON-bestand…", L"Plik JSON…" }},
  /* S_SAVE_CSV */ {{ L"CSV-Übersicht…", L"CSV overview…", L"Aperçu CSV…", L"Resumen CSV…", L"Riepilogo CSV…", L"CSV-overzicht…", L"Zestawienie CSV…" }},
  /* S_ST_SHORT */ {{ L"Kurztest starten", L"Start short test", L"Lancer le test court", L"Iniciar prueba corta", L"Avvia test breve", L"Korte test starten", L"Uruchom krótki test" }},
  /* S_ST_LONG */ {{ L"Erweiterten Test starten", L"Start extended test", L"Lancer le test étendu", L"Iniciar prueba extendida", L"Avvia test esteso", L"Uitgebreide test starten", L"Uruchom rozszerzony test" }},
  /* S_ST_ABORT */ {{ L"Laufenden Test abbrechen", L"Abort running test", L"Interrompre le test en cours", L"Cancelar la prueba en curso", L"Interrompi il test in corso", L"Lopende test afbreken", L"Przerwij trwający test" }},
  /* S_LANG_AUTO */ {{ L"Automatisch", L"Automatic", L"Automatique", L"Automático", L"Automatico", L"Automatisch", L"Automatycznie" }},

  /* S_H_GOOD */ {{ L"Gut", L"Good", L"Bon", L"Bueno", L"Buono", L"Goed", L"Dobry" }},
  /* S_H_CAUTION */ {{ L"Achtung", L"Caution", L"Attention", L"Precaución", L"Attenzione", L"Let op", L"Uwaga" }},
  /* S_H_BAD */ {{ L"Schlecht", L"Bad", L"Mauvais", L"Malo", L"Cattivo", L"Slecht", L"Zły" }},
  /* S_H_UNKNOWN */ {{ L"Unbekannt", L"Unknown", L"Inconnu", L"Desconocido", L"Sconosciuto", L"Onbekend", L"Nieznany" }},

  /* S_STAT_SCAN */ {{ L"Suche Laufwerke…", L"Searching for drives…", L"Recherche des disques…", L"Buscando unidades…", L"Ricerca delle unità…", L"Schijven zoeken…", L"Wyszukiwanie dysków…" }},
  /* S_STAT_READ */ {{ L"Lese Laufwerk {0} von {1}: {2}", L"Reading drive {0} of {1}: {2}", L"Lecture du disque {0} sur {1} : {2}", L"Leyendo unidad {0} de {1}: {2}", L"Lettura unità {0} di {1}: {2}", L"Schijf {0} van {1} lezen: {2}", L"Odczyt dysku {0} z {1}: {2}" }},
  /* S_STAT_FOUND */ {{ L"{0} Laufwerke gefunden – zuletzt aktualisiert {1}", L"{0} drives found – last refreshed {1}", L"{0} disques trouvés – dernière actualisation {1}", L"{0} unidades encontradas – última actualización {1}", L"{0} unità trovate – ultimo aggiornamento {1}", L"{0} schijven gevonden – laatst vernieuwd {1}", L"Znaleziono dysków: {0} – ostatnie odświeżenie {1}" }},
  /* S_STAT_FOUND_ONE */ {{ L"{0} Laufwerk gefunden – zuletzt aktualisiert {1}", L"{0} drive found – last refreshed {1}", L"{0} disque trouvé – dernière actualisation {1}", L"{0} unidad encontrada – última actualización {1}", L"{0} unità trovata – ultimo aggiornamento {1}", L"{0} schijf gevonden – laatst vernieuwd {1}", L"Znaleziono dysków: {0} – ostatnie odświeżenie {1}" }},
  /* S_STAT_NONE */ {{ L"Keine Laufwerke gefunden", L"No drives found", L"Aucun disque trouvé", L"No se encontraron unidades", L"Nessuna unità trovata", L"Geen schijven gevonden", L"Nie znaleziono dysków" }},
  /* S_STAT_SCANFAIL */ {{ L"smartctl konnte die Laufwerke nicht suchen", L"smartctl could not search for drives", L"smartctl n'a pas pu rechercher les disques", L"smartctl no pudo buscar las unidades", L"smartctl non ha potuto cercare le unità", L"smartctl kon niet naar schijven zoeken", L"smartctl nie mógł wyszukać dysków" }},
  /* S_STAT_NOSMARTCTL */ {{ L"smartctl.exe nicht gefunden: {0}", L"smartctl.exe not found: {0}", L"smartctl.exe introuvable : {0}", L"No se encontró smartctl.exe: {0}", L"smartctl.exe non trovato: {0}", L"smartctl.exe niet gevonden: {0}", L"Nie znaleziono smartctl.exe: {0}" }},
  /* S_STAT_DEMO */ {{ L"Demo-Modus: {0}", L"Demo mode: {0}", L"Mode démo : {0}", L"Modo demo: {0}", L"Modalità demo: {0}", L"Demomodus: {0}", L"Tryb demonstracyjny: {0}" }},
  /* S_READING */ {{ L"Wird gelesen…", L"Reading…", L"Lecture…", L"Leyendo…", L"Lettura…", L"Bezig met lezen…", L"Odczyt…" }},

  /* S_MODEL */ {{ L"Modell", L"Model", L"Modèle", L"Modelo", L"Modello", L"Model", L"Model" }},
  /* S_SERIAL */ {{ L"Seriennummer", L"Serial number", L"Numéro de série", L"Número de serie", L"Numero di serie", L"Serienummer", L"Numer seryjny" }},
  /* S_FIRMWARE */ {{ L"Firmware", L"Firmware", L"Firmware", L"Firmware", L"Firmware", L"Firmware", L"Oprogramowanie" }},
  /* S_INTERFACE */ {{ L"Schnittstelle", L"Interface", L"Interface", L"Interfaz", L"Interfaccia", L"Interface", L"Interfejs" }},
  /* S_CAPACITY */ {{ L"Kapazität", L"Capacity", L"Capacité", L"Capacidad", L"Capacità", L"Capaciteit", L"Pojemność" }},
  /* S_DEVICE */ {{ L"Gerät", L"Device", L"Périphérique", L"Dispositivo", L"Dispositivo", L"Apparaat", L"Urządzenie" }},
  /* S_FAMILY */ {{ L"Modellfamilie", L"Model family", L"Famille de modèles", L"Familia de modelos", L"Famiglia di modelli", L"Modelfamilie", L"Rodzina modeli" }},
  /* S_T_TEMP */ {{ L"Temperatur", L"Temperature", L"Température", L"Temperatura", L"Temperatura", L"Temperatuur", L"Temperatura" }},
  /* S_T_HOURS */ {{ L"Betriebsstunden", L"Power-on hours", L"Heures de fonctionnement", L"Horas de uso", L"Ore di accensione", L"Bedrijfsuren", L"Godziny pracy" }},
  /* S_T_CYCLES */ {{ L"Einschaltvorgänge", L"Power cycles", L"Mises sous tension", L"Encendidos", L"Accensioni", L"Inschakelingen", L"Włączenia" }},
  /* S_T_WRITTEN */ {{ L"Geschrieben", L"Written", L"Écrit", L"Escrito", L"Scritto", L"Geschreven", L"Zapisano" }},
  /* S_T_READ */ {{ L"Gelesen", L"Read", L"Lu", L"Leído", L"Letto", L"Gelezen", L"Odczytano" }},
  /* S_T_LIFE */ {{ L"Lebensdauer", L"Life left", L"Durée de vie", L"Vida útil", L"Vita residua", L"Levensduur", L"Żywotność" }},
  /* S_T_SPARE */ {{ L"Reserve", L"Spare", L"Réserve", L"Reserva", L"Riserva", L"Reserve", L"Rezerwa" }},
  /* S_YEARS */ {{ L"≈ {0} Jahre", L"≈ {0} years", L"≈ {0} ans", L"≈ {0} años", L"≈ {0} anni", L"≈ {0} jaar", L"≈ {0} lat" }},
  /* S_NA */ {{ L"–", L"–", L"–", L"–", L"–", L"–", L"–" }},
  /* S_FINDINGS */ {{ L"Bewertung", L"Assessment", L"Évaluation", L"Evaluación", L"Valutazione", L"Beoordeling", L"Ocena" }},
  /* S_NO_FINDINGS */ {{ L"Keine Auffälligkeiten", L"No issues found", L"Aucun problème détecté", L"No se detectaron problemas", L"Nessun problema rilevato", L"Geen problemen gevonden", L"Nie wykryto problemów" }},
  /* S_NO_DRIVE */ {{ L"Kein Laufwerk ausgewählt", L"No drive selected", L"Aucun disque sélectionné", L"Ninguna unidad seleccionada", L"Nessuna unità selezionata", L"Geen schijf geselecteerd", L"Nie wybrano dysku" }},
  /* S_LIFE_LEFT */ {{ L"{0} % Lebensdauer", L"{0} % life left", L"{0} % de durée de vie", L"{0} % de vida útil", L"{0} % di vita residua", L"{0} % levensduur", L"{0} % żywotności" }},

  /* S_R_SMART_FAILED */ {{ L"S.M.A.R.T.-Gesamtstatus: FEHLGESCHLAGEN – Laufwerk sichern und austauschen",
    L"S.M.A.R.T. overall status: FAILED – back up and replace the drive",
    L"État global S.M.A.R.T. : ÉCHEC – sauvegarder et remplacer le disque",
    L"Estado global S.M.A.R.T.: FALLO – haga una copia de seguridad y sustituya la unidad",
    L"Stato complessivo S.M.A.R.T.: FALLITO – eseguire un backup e sostituire l'unità",
    L"S.M.A.R.T.-totaalstatus: MISLUKT – maak een back-up en vervang de schijf",
    L"Ogólny stan S.M.A.R.T.: BŁĄD – wykonaj kopię zapasową i wymień dysk" }},
  /* S_R_SMART_NA */ {{ L"S.M.A.R.T. ist für dieses Gerät nicht verfügbar",
    L"S.M.A.R.T. is not available for this device",
    L"S.M.A.R.T. n'est pas disponible pour ce périphérique",
    L"S.M.A.R.T. no está disponible para este dispositivo",
    L"S.M.A.R.T. non è disponibile per questo dispositivo",
    L"S.M.A.R.T. is niet beschikbaar voor dit apparaat",
    L"S.M.A.R.T. nie jest dostępny dla tego urządzenia" }},
  /* S_R_ATTR_NOW */ {{ L"Attribut {0} unterschreitet den Schwellwert", L"Attribute {0} is below its threshold",
    L"L'attribut {0} est sous son seuil", L"El atributo {0} está por debajo de su umbral",
    L"L'attributo {0} è sotto la soglia", L"Attribuut {0} ligt onder de drempelwaarde", L"Atrybut {0} jest poniżej progu" }},
  /* S_R_ATTR_PAST */ {{ L"Attribut {0} hat den Schwellwert früher unterschritten", L"Attribute {0} was below its threshold in the past",
    L"L'attribut {0} a été sous son seuil par le passé", L"El atributo {0} estuvo por debajo de su umbral en el pasado",
    L"L'attributo {0} è stato sotto la soglia in passato", L"Attribuut {0} lag in het verleden onder de drempelwaarde", L"Atrybut {0} był w przeszłości poniżej progu" }},
  /* S_R_REALLOC */ {{ L"{0} ersetzte (neu zugewiesene) Sektoren", L"{0} reallocated sectors", L"{0} secteurs réalloués",
    L"{0} sectores reasignados", L"{0} settori riallocati", L"{0} opnieuw toegewezen sectoren", L"Przeniesione sektory: {0}" }},
  /* S_R_PENDING */ {{ L"{0} instabile Sektoren (warten auf Ersatz)", L"{0} pending (unstable) sectors", L"{0} secteurs instables en attente",
    L"{0} sectores pendientes (inestables)", L"{0} settori instabili in attesa", L"{0} instabiele sectoren (in afwachting)", L"Niestabilne sektory oczekujące: {0}" }},
  /* S_R_UNCORR */ {{ L"{0} nicht korrigierbare Sektoren", L"{0} uncorrectable sectors", L"{0} secteurs non corrigibles",
    L"{0} sectores no corregibles", L"{0} settori non correggibili", L"{0} niet-corrigeerbare sectoren", L"Nienaprawialne sektory: {0}" }},
  /* S_R_SPARE_LOW */ {{ L"Reserve unter Schwellwert ({0} % < {1} %)", L"Spare below threshold ({0} % < {1} %)", L"Réserve sous le seuil ({0} % < {1} %)",
    L"Reserva por debajo del umbral ({0} % < {1} %)", L"Riserva sotto la soglia ({0} % < {1} %)", L"Reserve onder drempelwaarde ({0} % < {1} %)", L"Rezerwa poniżej progu ({0} % < {1} %)" }},
  /* S_R_WEAR_HIGH */ {{ L"Lebensdauer zu {0} % verbraucht", L"{0} % of the rated endurance used", L"{0} % de l'endurance nominale utilisée",
    L"{0} % de la resistencia nominal utilizada", L"{0} % della durata nominale utilizzata", L"{0} % van de nominale levensduur verbruikt", L"Zużyto {0} % znamionowej wytrzymałości" }},
  /* S_R_WEAR_OVER */ {{ L"Nennlebensdauer überschritten ({0} % verbraucht)", L"Rated endurance exceeded ({0} % used)", L"Endurance nominale dépassée ({0} % utilisés)",
    L"Resistencia nominal superada ({0} % utilizado)", L"Durata nominale superata ({0} % utilizzato)", L"Nominale levensduur overschreden ({0} % verbruikt)", L"Przekroczono znamionową wytrzymałość (zużyto {0} %)" }},
  /* S_R_NVME_CRIT */ {{ L"Kritische Warnung der SSD: {0}", L"SSD critical warning: {0}", L"Avertissement critique du SSD : {0}",
    L"Advertencia crítica del SSD: {0}", L"Avviso critico dell'SSD: {0}", L"Kritieke waarschuwing van de SSD: {0}", L"Krytyczne ostrzeżenie SSD: {0}" }},
  /* S_CW_SPARE */ {{ L"Reserve unter Schwellwert", L"spare below threshold", L"réserve sous le seuil", L"reserva por debajo del umbral", L"riserva sotto la soglia", L"reserve onder drempelwaarde", L"rezerwa poniżej progu" }},
  /* S_CW_TEMP */ {{ L"Temperatur außerhalb des zulässigen Bereichs", L"temperature out of range", L"température hors limites", L"temperatura fuera de rango", L"temperatura fuori intervallo", L"temperatuur buiten bereik", L"temperatura poza zakresem" }},
  /* S_CW_RELIAB */ {{ L"Zuverlässigkeit beeinträchtigt", L"reliability degraded", L"fiabilité dégradée", L"fiabilidad degradada", L"affidabilità ridotta", L"betrouwbaarheid verminderd", L"obniżona niezawodność" }},
  /* S_CW_RO */ {{ L"nur noch lesbar", L"read-only", L"lecture seule", L"solo lectura", L"sola lettura", L"alleen-lezen", L"tylko do odczytu" }},
  /* S_CW_VMB */ {{ L"Sicherung des flüchtigen Speichers fehlgeschlagen", L"volatile memory backup failed", L"échec de la sauvegarde de la mémoire volatile",
    L"fallo de la copia de la memoria volátil", L"backup della memoria volatile non riuscito", L"back-up van vluchtig geheugen mislukt", L"błąd kopii pamięci ulotnej" }},
  /* S_CW_PMR */ {{ L"persistenter Speicherbereich nur lesbar", L"persistent memory region read-only", L"région de mémoire persistante en lecture seule",
    L"región de memoria persistente de solo lectura", L"area di memoria persistente in sola lettura", L"persistent geheugengebied alleen-lezen", L"obszar pamięci trwałej tylko do odczytu" }},
  /* S_R_MEDIA_ERR */ {{ L"{0} Medien- und Datenintegritätsfehler", L"{0} media and data integrity errors", L"{0} erreurs de support et d'intégrité des données",
    L"{0} errores de medio e integridad de datos", L"{0} errori di supporto e integrità dei dati", L"{0} medium- en gegevensintegriteitsfouten", L"Błędy nośnika i integralności danych: {0}" }},
  /* S_R_ST_FAILED */ {{ L"Letzter Selbsttest fehlgeschlagen: {0}", L"Last self-test failed: {0}", L"Le dernier autotest a échoué : {0}",
    L"La última autoprueba falló: {0}", L"Ultimo autotest non riuscito: {0}", L"Laatste zelftest mislukt: {0}", L"Ostatni autotest nie powiódł się: {0}" }},
  /* S_R_TEMP_HIGH */ {{ L"Temperatur hoch ({0} °C, Warnschwelle {1} °C)", L"High temperature ({0} °C, warning threshold {1} °C)", L"Température élevée ({0} °C, seuil d'alerte {1} °C)",
    L"Temperatura alta ({0} °C, umbral de aviso {1} °C)", L"Temperatura elevata ({0} °C, soglia di avviso {1} °C)", L"Hoge temperatuur ({0} °C, waarschuwingsdrempel {1} °C)", L"Wysoka temperatura ({0} °C, próg ostrzegawczy {1} °C)" }},
  /* S_R_CRC */ {{ L"{0} Übertragungsfehler (CRC) – Kabel und Anschluss prüfen", L"{0} transfer errors (CRC) – check cable and connector", L"{0} erreurs de transfert (CRC) – vérifier le câble et le connecteur",
    L"{0} errores de transferencia (CRC) – compruebe el cable y el conector", L"{0} errori di trasferimento (CRC) – controllare cavo e connettore", L"{0} overdrachtsfouten (CRC) – controleer kabel en aansluiting", L"Błędy transmisji (CRC): {0} – sprawdź kabel i złącze" }},
  /* S_R_ERRLOG */ {{ L"{0} Einträge im Fehlerprotokoll", L"{0} entries in the error log", L"{0} entrées dans le journal d'erreurs",
    L"{0} entradas en el registro de errores", L"{0} voci nel registro errori", L"{0} vermeldingen in het foutenlogboek", L"Wpisy w dzienniku błędów: {0}" }},
  /* S_R_READ_FAILED */ {{ L"Gerät konnte nicht gelesen werden: {0}", L"Device could not be read: {0}", L"Impossible de lire le périphérique : {0}",
    L"No se pudo leer el dispositivo: {0}", L"Impossibile leggere il dispositivo: {0}", L"Apparaat kon niet worden gelezen: {0}", L"Nie można odczytać urządzenia: {0}" }},

  /* S_TAB_ATTR */ {{ L"S.M.A.R.T.-Werte", L"S.M.A.R.T. values", L"Valeurs S.M.A.R.T.", L"Valores S.M.A.R.T.", L"Valori S.M.A.R.T.", L"S.M.A.R.T.-waarden", L"Wartości S.M.A.R.T." }},
  /* S_TAB_SELFTEST */ {{ L"Selbsttests", L"Self-tests", L"Autotests", L"Autopruebas", L"Autotest", L"Zelftests", L"Autotesty" }},
  /* S_TAB_ERRLOG */ {{ L"Fehlerprotokoll", L"Error log", L"Journal d'erreurs", L"Registro de errores", L"Registro errori", L"Foutenlogboek", L"Dziennik błędów" }},
  /* S_TAB_DETAILS */ {{ L"Details", L"Details", L"Détails", L"Detalles", L"Dettagli", L"Details", L"Szczegóły" }},
  /* S_TAB_RAW */ {{ L"Rohausgabe", L"Raw output", L"Sortie brute", L"Salida sin procesar", L"Output grezzo", L"Ruwe uitvoer", L"Surowe dane" }},
  /* S_C_ID */ {{ L"ID", L"ID", L"ID", L"ID", L"ID", L"ID", L"ID" }},
  /* S_C_ATTR */ {{ L"Attribut", L"Attribute", L"Attribut", L"Atributo", L"Attributo", L"Attribuut", L"Atrybut" }},
  /* S_C_VALUE */ {{ L"Wert", L"Value", L"Valeur", L"Valor", L"Valore", L"Waarde", L"Wartość" }},
  /* S_C_WORST */ {{ L"Schlechtester", L"Worst", L"Pire", L"Peor", L"Peggiore", L"Slechtste", L"Najgorsza" }},
  /* S_C_THRESH */ {{ L"Schwelle", L"Threshold", L"Seuil", L"Umbral", L"Soglia", L"Drempel", L"Próg" }},
  /* S_C_RAW */ {{ L"Rohwert", L"Raw value", L"Valeur brute", L"Valor bruto", L"Valore grezzo", L"Ruwe waarde", L"Wartość surowa" }},
  /* S_C_STATUS */ {{ L"Status", L"Status", L"État", L"Estado", L"Stato", L"Status", L"Stan" }},
  /* S_C_PROPERTY */ {{ L"Eigenschaft", L"Property", L"Propriété", L"Propiedad", L"Proprietà", L"Eigenschap", L"Właściwość" }},
  /* S_C_NUM */ {{ L"Nr.", L"No.", L"N°", L"N.º", L"N.", L"Nr.", L"Nr" }},
  /* S_C_TYPE */ {{ L"Test", L"Test", L"Test", L"Prueba", L"Test", L"Test", L"Test" }},
  /* S_C_REMAIN */ {{ L"Rest", L"Remaining", L"Restant", L"Restante", L"Rimanente", L"Resterend", L"Pozostało" }},
  /* S_C_HOURS */ {{ L"Betriebsstunden", L"Power-on hours", L"Heures", L"Horas", L"Ore", L"Bedrijfsuren", L"Godziny" }},
  /* S_C_LBA */ {{ L"Erster Fehler (LBA)", L"First error (LBA)", L"Première erreur (LBA)", L"Primer error (LBA)", L"Primo errore (LBA)", L"Eerste fout (LBA)", L"Pierwszy błąd (LBA)" }},
  /* S_C_COUNT */ {{ L"Zähler", L"Count", L"Compteur", L"Contador", L"Contatore", L"Teller", L"Licznik" }},
  /* S_C_DESC */ {{ L"Beschreibung", L"Description", L"Description", L"Descripción", L"Descrizione", L"Beschrijving", L"Opis" }},
  /* S_ATTR_OK */ {{ L"OK", L"OK", L"OK", L"OK", L"OK", L"OK", L"OK" }},
  /* S_FAILING_NOW */ {{ L"Unter Schwelle", L"Failing now", L"Sous le seuil", L"Bajo el umbral", L"Sotto soglia", L"Onder drempel", L"Poniżej progu" }},
  /* S_FAILED_PAST */ {{ L"Früher unter Schwelle", L"Failed in the past", L"Sous le seuil par le passé", L"Bajo el umbral en el pasado", L"Sotto soglia in passato", L"Vroeger onder drempel", L"Wcześniej poniżej progu" }},

  /* S_ST_RUNNING */ {{ L"Selbsttest läuft: {0} % erledigt", L"Self-test running: {0} % done", L"Autotest en cours : {0} % effectué",
    L"Autoprueba en curso: {0} % completado", L"Autotest in corso: {0} % completato", L"Zelftest bezig: {0} % voltooid", L"Autotest w toku: wykonano {0} %" }},
  /* S_ST_STARTED */ {{ L"Selbsttest gestartet", L"Self-test started", L"Autotest lancé", L"Autoprueba iniciada", L"Autotest avviato", L"Zelftest gestart", L"Autotest uruchomiony" }},
  /* S_ST_ABORTED */ {{ L"Selbsttest abgebrochen", L"Self-test aborted", L"Autotest interrompu", L"Autoprueba cancelada", L"Autotest interrotto", L"Zelftest afgebroken", L"Autotest przerwany" }},
  /* S_ST_START_FAILED */ {{ L"Selbsttest konnte nicht gestartet werden:\n\n{0}", L"The self-test could not be started:\n\n{0}", L"Impossible de lancer l'autotest :\n\n{0}",
    L"No se pudo iniciar la autoprueba:\n\n{0}", L"Impossibile avviare l'autotest:\n\n{0}", L"De zelftest kon niet worden gestart:\n\n{0}", L"Nie można uruchomić autotestu:\n\n{0}" }},
  /* S_ST_DONE */ {{ L"Selbsttest beendet: {0}", L"Self-test finished: {0}", L"Autotest terminé : {0}", L"Autoprueba finalizada: {0}", L"Autotest terminato: {0}", L"Zelftest voltooid: {0}", L"Autotest zakończony: {0}" }},
  /* S_ST_ASK_SHORT */ {{ L"Kurztest auf diesem Laufwerk starten?", L"Start the short self-test on this drive?", L"Lancer l'autotest court sur ce disque ?", L"¿Iniciar la autoprueba corta en esta unidad?", L"Avviare l'autotest breve su questa unità?", L"De korte zelftest op deze schijf starten?", L"Uruchomić krótki autotest na tym dysku?" }},
  /* S_ST_ASK_LONG */ {{ L"Erweiterten Test auf diesem Laufwerk starten?", L"Start the extended self-test on this drive?", L"Lancer l'autotest étendu sur ce disque ?", L"¿Iniciar la autoprueba extendida en esta unidad?", L"Avviare l'autotest esteso su questa unità?", L"De uitgebreide zelftest op deze schijf starten?", L"Uruchomić rozszerzony autotest na tym dysku?" }},
  /* S_ST_CONFIRM */ {{ L"Der Test liest nur und verändert keine Daten. Das Laufwerk bleibt nutzbar, ist währenddessen aber langsamer.", L"The test only reads and does not change any data. The drive stays usable but is slower while the test runs.", L"Le test se contente de lire et ne modifie aucune donnée. Le disque reste utilisable mais est plus lent pendant le test.", L"La prueba solo lee y no modifica ningún dato. La unidad sigue siendo utilizable, pero es más lenta durante la prueba.", L"Il test esegue solo letture e non modifica alcun dato. L'unità resta utilizzabile, ma è più lenta durante il test.", L"De test leest alleen en wijzigt geen gegevens. De schijf blijft bruikbaar, maar is tijdens de test trager.", L"Test tylko odczytuje dane i niczego nie zmienia. Dysk pozostaje dostępny, ale podczas testu działa wolniej." }},
  /* S_ST_CONFIRM_TIME */ {{ L"Voraussichtliche Dauer: etwa {0} min.", L"Expected duration: about {0} min.", L"Durée prévue : environ {0} min.",
    L"Duración prevista: unos {0} min.", L"Durata prevista: circa {0} min.", L"Verwachte duur: ongeveer {0} min.", L"Przewidywany czas: około {0} min." }},
  /* S_ST_NOT_SUPPORTED */ {{ L"Dieses Laufwerk unterstützt keine Selbsttests.", L"This drive does not support self-tests.", L"Ce disque ne prend pas en charge les autotests.",
    L"Esta unidad no admite autopruebas.", L"Questa unità non supporta gli autotest.", L"Deze schijf ondersteunt geen zelftests.", L"Ten dysk nie obsługuje autotestów." }},
  /* S_ST_NO_RUNNING */ {{ L"Auf diesem Laufwerk läuft kein Selbsttest.", L"No self-test is running on this drive.", L"Aucun autotest n'est en cours sur ce disque.",
    L"No hay ninguna autoprueba en curso en esta unidad.", L"Nessun autotest in corso su questa unità.", L"Er loopt geen zelftest op deze schijf.", L"Na tym dysku nie trwa żaden autotest." }},
  /* S_ST_NONE_LOGGED */ {{ L"Keine Selbsttests protokolliert", L"No self-tests logged", L"Aucun autotest enregistré", L"No hay autopruebas registradas", L"Nessun autotest registrato", L"Geen zelftests vastgelegd", L"Brak zapisanych autotestów" }},
  /* S_ERRLOG_EMPTY */ {{ L"Keine Fehler protokolliert", L"No errors logged", L"Aucune erreur enregistrée", L"No hay errores registrados", L"Nessun errore registrato", L"Geen fouten vastgelegd", L"Brak zapisanych błędów" }},

  /* S_EXPORT_OK */ {{ L"Gespeichert: {0}", L"Saved: {0}", L"Enregistré : {0}", L"Guardado: {0}", L"Salvato: {0}", L"Opgeslagen: {0}", L"Zapisano: {0}" }},
  /* S_EXPORT_FAIL */ {{ L"Die Datei konnte nicht gespeichert werden:\n{0}", L"The file could not be saved:\n{0}", L"Impossible d'enregistrer le fichier :\n{0}",
    L"No se pudo guardar el archivo:\n{0}", L"Impossibile salvare il file:\n{0}", L"Het bestand kon niet worden opgeslagen:\n{0}", L"Nie można zapisać pliku:\n{0}" }},
  /* S_REPORT_TITLE */ {{ L"Laufwerksbericht", L"Drive report", L"Rapport des disques", L"Informe de unidades", L"Report delle unità", L"Schijfrapport", L"Raport dysków" }},
  /* S_REPORT_COMPUTER */ {{ L"Computer", L"Computer", L"Ordinateur", L"Equipo", L"Computer", L"Computer", L"Komputer" }},
  /* S_REPORT_DATE */ {{ L"Erstellt", L"Created", L"Créé le", L"Creado", L"Creato", L"Gemaakt", L"Utworzono" }},
  /* S_REPORT_CREATED_WITH */ {{ L"Erstellt mit {0}", L"Created with {0}", L"Créé avec {0}", L"Creado con {0}", L"Creato con {0}", L"Gemaakt met {0}", L"Utworzono za pomocą {0}" }},

  /* S_AB_VERSION */ {{ L"Version {0}", L"Version {0}", L"Version {0}", L"Versión {0}", L"Versione {0}", L"Versie {0}", L"Wersja {0}" }},
  /* S_AB_USES */ {{ L"Verwendet smartctl aus smartmontools (GPL-2.0-or-later):", L"Uses smartctl from smartmontools (GPL-2.0-or-later):",
    L"Utilise smartctl de smartmontools (GPL-2.0-or-later) :", L"Utiliza smartctl de smartmontools (GPL-2.0-or-later):",
    L"Utilizza smartctl di smartmontools (GPL-2.0-or-later):", L"Gebruikt smartctl uit smartmontools (GPL-2.0-or-later):", L"Korzysta z programu smartctl z pakietu smartmontools (GPL-2.0-or-later):" }},
  /* S_AB_LICENSE */ {{ L"Lizenz: GPL-3.0-or-later mit Namensnennung (siehe NOTICE)", L"License: GPL-3.0-or-later with attribution (see NOTICE)",
    L"Licence : GPL-3.0-or-later avec attribution (voir NOTICE)", L"Licencia: GPL-3.0-or-later con atribución (ver NOTICE)",
    L"Licenza: GPL-3.0-or-later con attribuzione (vedere NOTICE)", L"Licentie: GPL-3.0-or-later met naamsvermelding (zie NOTICE)", L"Licencja: GPL-3.0-or-later z uznaniem autorstwa (zob. NOTICE)" }},
  /* S_AB_SMARTCTL */ {{ L"smartctl-Version: {0}", L"smartctl version: {0}", L"Version de smartctl : {0}", L"Versión de smartctl: {0}", L"Versione di smartctl: {0}", L"smartctl-versie: {0}", L"Wersja smartctl: {0}" }},
  /* S_D_SECTOR */ {{ L"Sektorgröße (logisch/physisch)", L"Sector size (logical/physical)", L"Taille de secteur (logique/physique)", L"Tamaño de sector (lógico/físico)", L"Dimensione settore (logica/fisica)", L"Sectorgrootte (logisch/fysiek)", L"Rozmiar sektora (logiczny/fizyczny)" }},
  /* S_D_ROTATION */ {{ L"Drehzahl", L"Rotation rate", L"Vitesse de rotation", L"Velocidad de rotación", L"Velocità di rotazione", L"Toerental", L"Prędkość obrotowa" }},
  /* S_D_FORMFACTOR */ {{ L"Bauform", L"Form factor", L"Format", L"Formato", L"Formato", L"Vormfactor", L"Format" }},
  /* S_D_TRIM */ {{ L"TRIM", L"TRIM", L"TRIM", L"TRIM", L"TRIM", L"TRIM", L"TRIM" }},
  /* S_D_WCACHE */ {{ L"Schreibcache", L"Write cache", L"Cache d'écriture", L"Caché de escritura", L"Cache di scrittura", L"Schrijfcache", L"Pamięć podręczna zapisu" }},
  /* S_D_SECURITY */ {{ L"ATA-Sicherheit", L"ATA security", L"Sécurité ATA", L"Seguridad ATA", L"Sicurezza ATA", L"ATA-beveiliging", L"Zabezpieczenia ATA" }},
  /* S_D_SMART_EN */ {{ L"S.M.A.R.T. verfügbar / aktiviert", L"S.M.A.R.T. available / enabled", L"S.M.A.R.T. disponible / activé", L"S.M.A.R.T. disponible / activado", L"S.M.A.R.T. disponibile / attivo", L"S.M.A.R.T. beschikbaar / ingeschakeld", L"S.M.A.R.T. dostępny / włączony" }},
  /* S_D_STANDARD */ {{ L"Standard", L"Standard", L"Norme", L"Estándar", L"Standard", L"Standaard", L"Standard" }},
  /* S_D_PCIVENDOR */ {{ L"PCI-Hersteller-ID", L"PCI vendor ID", L"ID fournisseur PCI", L"ID de fabricante PCI", L"ID produttore PCI", L"PCI-leveranciers-ID", L"Identyfikator producenta PCI" }},
  /* S_D_NAMESPACES */ {{ L"Namespaces", L"Namespaces", L"Espaces de noms", L"Espacios de nombres", L"Namespace", L"Namespaces", L"Przestrzenie nazw" }},
  /* S_D_FWSLOTS */ {{ L"Firmware-Slots", L"Firmware slots", L"Emplacements firmware", L"Ranuras de firmware", L"Slot firmware", L"Firmwareslots", L"Gniazda oprogramowania" }},
  /* S_D_TEMP_THRESH */ {{ L"Temperaturschwellen (Warnung/kritisch)", L"Temperature thresholds (warning/critical)", L"Seuils de température (alerte/critique)", L"Umbrales de temperatura (aviso/crítico)", L"Soglie di temperatura (avviso/critica)", L"Temperatuurdrempels (waarschuwing/kritiek)", L"Progi temperatury (ostrzeżenie/krytyczny)" }},
  /* S_D_SMARTCTL_VER */ {{ L"smartctl-Version", L"smartctl version", L"Version de smartctl", L"Versión de smartctl", L"Versione di smartctl", L"smartctl-versie", L"Wersja smartctl" }},
  /* S_D_EXIT */ {{ L"smartctl-Rückgabewert", L"smartctl exit status", L"Code de sortie de smartctl", L"Código de salida de smartctl", L"Codice di uscita di smartctl", L"smartctl-afsluitcode", L"Kod wyjścia smartctl" }},
  /* S_D_FORMAT_CAPS */ {{ L"Format NVM (sicheres Löschen)", L"Format NVM (secure erase)", L"Format NVM (effacement sécurisé)", L"Format NVM (borrado seguro)", L"Format NVM (cancellazione sicura)", L"Format NVM (veilig wissen)", L"Format NVM (bezpieczne usuwanie)" }},
  /* S_D_SANITIZE_CAPS */ {{ L"Sanitize-Verfahren", L"Sanitize methods", L"Méthodes Sanitize", L"Métodos Sanitize", L"Metodi Sanitize", L"Sanitize-methoden", L"Metody Sanitize" }},
  /* S_D_OPT_CMDS */ {{ L"Optionale Befehle", L"Optional commands", L"Commandes optionnelles", L"Comandos opcionales", L"Comandi opzionali", L"Optionele opdrachten", L"Polecenia opcjonalne" }},
  /* S_YES */ {{ L"Ja", L"Yes", L"Oui", L"Sí", L"Sì", L"Ja", L"Tak" }},
  /* S_NO */ {{ L"Nein", L"No", L"Non", L"No", L"No", L"Nee", L"Nie" }},
  /* S_SSD_NOROT */ {{ L"SSD (keine Drehzahl)", L"SSD (non-rotating)", L"SSD (sans rotation)", L"SSD (sin rotación)", L"SSD (non rotante)", L"SSD (niet-roterend)", L"SSD (bez obrotów)" }},
  /* S_D_LBA_SIZE */ {{ L"Sektorgröße", L"Sector size", L"Taille de secteur", L"Tamaño de sector", L"Dimensione settore", L"Sectorgrootte", L"Rozmiar sektora" }},
  /* S_DEMO_NO_ACTION */ {{ L"Im Demo-Modus nicht verfügbar.", L"Not available in demo mode.", L"Non disponible en mode démo.", L"No disponible en modo demo.", L"Non disponibile in modalità demo.", L"Niet beschikbaar in demomodus.", L"Niedostępne w trybie demonstracyjnym." }},
  /* S_BUSY */ {{ L"Bitte warten, die Laufwerke werden gerade gelesen.", L"Please wait, the drives are being read.", L"Veuillez patienter, lecture des disques en cours.", L"Espere, se están leyendo las unidades.", L"Attendere, lettura delle unità in corso.", L"Even geduld, de schijven worden gelezen.", L"Proszę czekać, trwa odczyt dysków." }},
  /* S_RAW_LOADING */ {{ L"Die Rohausgabe wird noch gelesen…", L"The raw output is still being read…", L"La sortie brute est encore en cours de lecture…", L"La salida sin procesar aún se está leyendo…", L"L'output grezzo è ancora in lettura…", L"De ruwe uitvoer wordt nog gelezen…", L"Surowe dane są jeszcze odczytywane…" }},
  /* S_EXPORT_PENDING */ {{ L"Wird gespeichert, sobald alle Laufwerke gelesen sind…", L"Will be saved as soon as all drives have been read…", L"Sera enregistré dès que tous les disques auront été lus…", L"Se guardará en cuanto se hayan leído todas las unidades…", L"Verrà salvato non appena tutte le unità saranno lette…", L"Wordt opgeslagen zodra alle schijven zijn gelezen…", L"Zostanie zapisane po odczytaniu wszystkich dysków…" }},
  /* S_STAT_DETAILS */ {{ L"Lese Details {0} von {1}…", L"Reading details {0} of {1}…", L"Lecture des détails {0} sur {1}…", L"Leyendo detalles {0} de {1}…", L"Lettura dettagli {0} di {1}…", L"Details {0} van {1} lezen…", L"Odczyt szczegółów {0} z {1}…" }},
  /* S_SPLASH_READ */ {{ L"Lese Laufwerk {0} von {1}…", L"Reading drive {0} of {1}…", L"Lecture du disque {0} sur {1}…", L"Leyendo unidad {0} de {1}…", L"Lettura unità {0} di {1}…", L"Schijf {0} van {1} lezen…", L"Odczyt dysku {0} z {1}…" }},
  /* S_DISK */ {{ L"Datenträger {0}", L"Disk {0}", L"Disque {0}", L"Disco {0}", L"Disco {0}", L"Schijf {0}", L"Dysk {0}" }},
  /* S_SMARTCTL_NAME */ {{ L"Name für smartctl", L"Name for smartctl", L"Nom pour smartctl", L"Nombre para smartctl", L"Nome per smartctl", L"Naam voor smartctl", L"Nazwa dla smartctl" }},
  /* S_ST_STARTING */ {{ L"Selbsttest wird gestartet…", L"Starting the self-test…", L"Lancement de l'autotest…", L"Iniciando la autoprueba…", L"Avvio dell'autotest…", L"Zelftest wordt gestart…", L"Uruchamianie autotestu…" }},
  /* S_ST_NOT_RUN */ {{ L"Kein Ergebnis, Test offenbar nicht ausgeführt", L"No result, the test apparently did not run", L"Aucun résultat, test apparemment non exécuté", L"Sin resultado, al parecer no se ejecutó", L"Nessun risultato, test apparentemente non eseguito", L"Geen resultaat, test blijkbaar niet uitgevoerd", L"Brak wyniku, test chyba się nie wykonał" }},
  /* S_ST_NO_RESULT */ {{ L"Test beendet, aber kein Ergebnis im Protokoll", L"Test finished, but no result in the log", L"Test terminé, aucun résultat dans le journal", L"Prueba finalizada, sin resultado en el registro", L"Test terminato, nessun risultato nel registro", L"Test voltooid, geen resultaat in het logboek", L"Test zakończony, brak wyniku w dzienniku" }},
  /* S_ST_NO_LOG */ {{ L"Laufwerk führt kein Selbsttest-Protokoll", L"This drive keeps no self-test log", L"Ce disque ne tient pas de journal d'autotests", L"La unidad no lleva registro de autopruebas", L"L'unità non tiene un registro degli autotest", L"Schijf houdt geen zelftestlogboek bij", L"Dysk nie prowadzi dziennika autotestów" }},
  /* S_ST_NO_LOG_ASK */ {{ L"Hinweis: Dieses Laufwerk führt kein Selbsttest-Protokoll. Manche dieser Laufwerke nehmen den Test an, führen ihn aber nicht aus.", L"Note: This drive keeps no self-test log. Some of these drives accept the test but do not run it.", L"Remarque : ce disque ne tient pas de journal d'autotests. Certains de ces disques acceptent le test mais ne l'exécutent pas.", L"Nota: esta unidad no lleva registro de autopruebas. Algunas de estas unidades aceptan la prueba, pero no la ejecutan.", L"Nota: questa unità non tiene un registro degli autotest. Alcune di queste unità accettano il test ma non lo eseguono.", L"Let op: deze schijf houdt geen zelftestlogboek bij. Sommige van deze schijven accepteren de test, maar voeren hem niet uit.", L"Uwaga: ten dysk nie prowadzi dziennika autotestów. Niektóre takie dyski przyjmują test, ale go nie wykonują." }},
  /* S_ST_NOT_RUN_WHY */ {{ L"Das Laufwerk hat den Test angenommen, aber nicht ausgeführt.\n\nManche SSDs führen nach einem Selbsttest den nächsten erst nach einem Neustart des PCs aus. Bitte den PC neu starten und den Test dann noch einmal starten.", L"The drive accepted the test but did not run it.\n\nAfter a self-test, some SSDs run the next one only after the PC has been restarted. Please restart the PC and then start the test again.", L"Le disque a accepté le test mais ne l'a pas exécuté.\n\nAprès un autotest, certains SSD n'exécutent le suivant qu'après un redémarrage du PC. Redémarrez le PC, puis relancez le test.", L"La unidad ha aceptado la prueba, pero no la ha ejecutado.\n\nDespués de una autoprueba, algunos SSD solo ejecutan la siguiente tras reiniciar el PC. Reinicie el PC y vuelva a iniciar la prueba.", L"L'unità ha accettato il test ma non lo ha eseguito.\n\nDopo un autotest, alcuni SSD eseguono il successivo solo dopo il riavvio del PC. Riavviare il PC e avviare di nuovo il test.", L"De schijf heeft de test geaccepteerd, maar niet uitgevoerd.\n\nNa een zelftest voeren sommige SSD's de volgende pas uit nadat de pc opnieuw is opgestart. Start de pc opnieuw op en start de test daarna nog een keer.", L"Dysk przyjął test, ale go nie wykonał.\n\nPo autoteście niektóre dyski SSD wykonują następny dopiero po ponownym uruchomieniu komputera. Uruchom komputer ponownie, a potem jeszcze raz rozpocznij test." }},
  /* S_ST_NO_ANSWER */ {{ L"Laufwerk antwortet nicht, Ergebnis unbekannt", L"Drive does not answer, result unknown", L"Le disque ne répond pas, résultat inconnu", L"La unidad no responde, resultado desconocido", L"L'unità non risponde, risultato sconosciuto", L"Schijf antwoordt niet, resultaat onbekend", L"Dysk nie odpowiada, wynik nieznany" }},
  /* S_DB_MENU */ {{ L"Laufwerksdatenbank aktualisieren…", L"Update drive database…", L"Mettre à jour la base de données des disques…", L"Actualizar la base de datos de unidades…", L"Aggiorna il database delle unità…", L"Schijfdatabase bijwerken…", L"Aktualizuj bazę danych dysków…" }},
  /* S_DB_ASK */ {{ L"Die Laufwerksdatenbank von smartmontools sagt, was die S.M.A.R.T.-Werte eines Modells bedeuten und wie USB-Adapter angesprochen werden. Eine neue Fassung hilft vor allem bei neuen Laufwerken.\n\nInstalliert: {0}\n\nJetzt bei GitHub nach einer neuen Fassung suchen und sie installieren? Übertragen werden dabei keine Daten über die Laufwerke.", L"The drive database of smartmontools tells what the S.M.A.R.T. values of a model mean and how to talk to USB adapters. A new version helps most with new drives.\n\nInstalled: {0}\n\nLook for a new version on GitHub and install it now? No data about your drives is sent.", L"La base de données des disques de smartmontools indique la signification des valeurs S.M.A.R.T. de chaque modèle et comment communiquer avec les adaptateurs USB. Une nouvelle version est surtout utile pour les disques récents.\n\nInstallée : {0}\n\nRechercher une nouvelle version sur GitHub et l'installer maintenant ? Aucune donnée sur vos disques n'est envoyée.", L"La base de datos de unidades de smartmontools indica qué significan los valores S.M.A.R.T. de cada modelo y cómo comunicarse con los adaptadores USB. Una versión nueva ayuda sobre todo con unidades nuevas.\n\nInstalada: {0}\n\n¿Buscar ahora una versión nueva en GitHub e instalarla? No se envía ningún dato sobre sus unidades.", L"Il database delle unità di smartmontools indica il significato dei valori S.M.A.R.T. di ogni modello e come comunicare con gli adattatori USB. Una nuova versione è utile soprattutto per le unità recenti.\n\nInstallato: {0}\n\nCercare ora una nuova versione su GitHub e installarla? Non vengono inviati dati sulle unità.", L"De schijfdatabase van smartmontools vertelt wat de S.M.A.R.T.-waarden van een model betekenen en hoe USB-adapters worden aangesproken. Een nieuwe versie helpt vooral bij nieuwe schijven.\n\nGeïnstalleerd: {0}\n\nNu op GitHub naar een nieuwe versie zoeken en die installeren? Er worden geen gegevens over uw schijven verzonden.", L"Baza danych dysków smartmontools określa, co oznaczają wartości S.M.A.R.T. danego modelu i jak komunikować się z adapterami USB. Nowa wersja pomaga przede wszystkim przy nowych dyskach.\n\nZainstalowana: {0}\n\nWyszukać teraz nową wersję w serwisie GitHub i ją zainstalować? Żadne dane o dyskach nie są wysyłane." }},
  /* S_DB_RUNNING */ {{ L"Laufwerksdatenbank wird aktualisiert…", L"Updating the drive database…", L"Mise à jour de la base de données des disques…", L"Actualizando la base de datos de unidades…", L"Aggiornamento del database delle unità…", L"Schijfdatabase wordt bijgewerkt…", L"Aktualizowanie bazy danych dysków…" }},
  /* S_DB_UPDATED */ {{ L"Die Laufwerksdatenbank wurde aktualisiert: {0}\n\nDie Laufwerke werden jetzt neu gelesen.", L"The drive database has been updated: {0}\n\nThe drives will now be read again.", L"La base de données des disques a été mise à jour : {0}\n\nLes disques vont maintenant être relus.", L"La base de datos de unidades se ha actualizado: {0}\n\nAhora se volverán a leer las unidades.", L"Il database delle unità è stato aggiornato: {0}\n\nOra le unità verranno rilette.", L"De schijfdatabase is bijgewerkt: {0}\n\nDe schijven worden nu opnieuw gelezen.", L"Baza danych dysków została zaktualizowana: {0}\n\nDyski zostaną teraz ponownie odczytane." }},
  /* S_DB_CURRENT */ {{ L"Die Laufwerksdatenbank ist aktuell: {0}", L"The drive database is up to date: {0}", L"La base de données des disques est à jour : {0}", L"La base de datos de unidades está actualizada: {0}", L"Il database delle unità è aggiornato: {0}", L"De schijfdatabase is actueel: {0}", L"Baza danych dysków jest aktualna: {0}" }},
  /* S_DB_E_DOWNLOAD */ {{ L"Die Laufwerksdatenbank konnte nicht heruntergeladen werden ({0}).\n\nBitte die Internetverbindung prüfen und es später erneut versuchen.", L"The drive database could not be downloaded ({0}).\n\nPlease check the internet connection and try again later.", L"La base de données des disques n'a pas pu être téléchargée ({0}).\n\nVérifiez la connexion Internet et réessayez plus tard.", L"No se pudo descargar la base de datos de unidades ({0}).\n\nCompruebe la conexión a Internet e inténtelo más tarde.", L"Impossibile scaricare il database delle unità ({0}).\n\nControllare la connessione a Internet e riprovare più tardi.", L"De schijfdatabase kon niet worden gedownload ({0}).\n\nControleer de internetverbinding en probeer het later opnieuw.", L"Nie udało się pobrać bazy danych dysków ({0}).\n\nSprawdź połączenie z Internetem i spróbuj ponownie później." }},
  /* S_DB_E_SIGNATURE */ {{ L"Die digitale Signatur der heruntergeladenen Laufwerksdatenbank ist ungültig. Sie wurde nicht installiert, die bisherige bleibt in Gebrauch.", L"The digital signature of the downloaded drive database is not valid. It has not been installed, the previous one stays in use.", L"La signature numérique de la base de données téléchargée n'est pas valide. Elle n'a pas été installée, la précédente reste utilisée.", L"La firma digital de la base de datos descargada no es válida. No se ha instalado; se sigue usando la anterior.", L"La firma digitale del database scaricato non è valida. Non è stato installato, resta in uso quello precedente.", L"De digitale handtekening van de gedownloade schijfdatabase is ongeldig. Deze is niet geïnstalleerd, de vorige blijft in gebruik.", L"Podpis cyfrowy pobranej bazy danych dysków jest nieprawidłowy. Nie została zainstalowana, nadal używana jest poprzednia." }},
  /* S_DB_E_REJECTED */ {{ L"Die neue Laufwerksdatenbank ({0}) passt nicht zum mitgelieferten smartctl und wurde nicht installiert. Eine neue Version von DriveToolbox hilft wahrscheinlich.", L"The new drive database ({0}) does not fit the bundled smartctl and has not been installed. A new version of DriveToolbox will probably help.", L"La nouvelle base de données ({0}) n'est pas compatible avec le smartctl fourni et n'a pas été installée. Une nouvelle version de DriveToolbox devrait résoudre le problème.", L"La nueva base de datos ({0}) no es compatible con el smartctl incluido y no se ha instalado. Probablemente ayude una versión nueva de DriveToolbox.", L"Il nuovo database ({0}) non è compatibile con lo smartctl incluso e non è stato installato. Probabilmente serve una nuova versione di DriveToolbox.", L"De nieuwe schijfdatabase ({0}) past niet bij de meegeleverde smartctl en is niet geïnstalleerd. Een nieuwe versie van DriveToolbox helpt waarschijnlijk.", L"Nowa baza danych dysków ({0}) nie pasuje do dołączonego smartctl i nie została zainstalowana. Prawdopodobnie pomoże nowa wersja DriveToolbox." }},
  /* S_DB_E_WRITE */ {{ L"Die Laufwerksdatenbank konnte nicht gespeichert werden:\n{0}\n\nIst der Ordner schreibgeschützt?", L"The drive database could not be saved:\n{0}\n\nIs the folder write-protected?", L"La base de données des disques n'a pas pu être enregistrée :\n{0}\n\nLe dossier est-il protégé en écriture ?", L"No se pudo guardar la base de datos de unidades:\n{0}\n\n¿Está la carpeta protegida contra escritura?", L"Impossibile salvare il database delle unità:\n{0}\n\nLa cartella è protetta da scrittura?", L"De schijfdatabase kon niet worden opgeslagen:\n{0}\n\nIs de map tegen schrijven beveiligd?", L"Nie udało się zapisać bazy danych dysków:\n{0}\n\nCzy folder jest chroniony przed zapisem?" }},
  /* S_AB_DB */ {{ L"Laufwerksdatenbank: {0}", L"Drive database: {0}", L"Base de données des disques : {0}", L"Base de datos de unidades: {0}", L"Database delle unità: {0}", L"Schijfdatabase: {0}", L"Baza danych dysków: {0}" }},
  /* S_OPTIONS */ {{ L"Optionen", L"Options", L"Options", L"Opciones", L"Opzioni", L"Opties", L"Opcje" }},
  /* S_OP_AUTO */ {{ L"Automatisch aktualisieren", L"Refresh automatically", L"Actualiser automatiquement", L"Actualizar automáticamente", L"Aggiorna automaticamente", L"Automatisch vernieuwen", L"Odświeżaj automatycznie" }},
  /* S_OP_OFF */ {{ L"Aus", L"Off", L"Désactivé", L"Desactivado", L"Disattivato", L"Uit", L"Wyłączone" }},
  /* S_OP_MINUTES */ {{ L"Alle {0} min", L"Every {0} min", L"Toutes les {0} min", L"Cada {0} min", L"Ogni {0} min", L"Elke {0} min", L"Co {0} min" }},
  /* S_OP_SOUND */ {{ L"Signalton bei schlechterer Bewertung", L"Sound when a rating gets worse", L"Signal sonore si une évaluation se dégrade", L"Sonido si empeora una evaluación", L"Suono se una valutazione peggiora", L"Geluid als een beoordeling verslechtert", L"Dźwięk przy pogorszeniu oceny" }},
  /* S_OP_EVENTLOG */ {{ L"Bewertungsänderungen ins Windows-Ereignisprotokoll schreiben", L"Write rating changes to the Windows event log", L"Consigner les changements d'évaluation dans le journal des événements Windows", L"Registrar los cambios de evaluación en el registro de eventos de Windows", L"Scrivi le variazioni di valutazione nel registro eventi di Windows", L"Wijzigingen van de beoordeling in het Windows-gebeurtenislogboek schrijven", L"Zapisuj zmiany oceny w dzienniku zdarzeń systemu Windows" }},
  /* S_OP_HIDE */ {{ L"Seriennummern ausblenden", L"Hide serial numbers", L"Masquer les numéros de série", L"Ocultar los números de serie", L"Nascondi i numeri di serie", L"Serienummers verbergen", L"Ukryj numery seryjne" }},
  /* S_SAVE_IMAGE */ {{ L"Bild des Fensters (PNG)…", L"Picture of the window (PNG)…", L"Image de la fenêtre (PNG)…", L"Imagen de la ventana (PNG)…", L"Immagine della finestra (PNG)…", L"Afbeelding van het venster (PNG)…", L"Obraz okna (PNG)…" }},
  /* S_STAT_ASLEEP */ {{ L"{0} im Ruhezustand, nicht geweckt", L"{0} in standby, not woken up", L"{0} en veille, non réveillé(s)", L"{0} en reposo, sin activar", L"{0} in standby, non riattivate", L"{0} in stand-by, niet gewekt", L"w stanie wstrzymania, nie wybudzono: {0}" }},
  /* S_OLD_VALUES */ {{ L"Im Ruhezustand, nicht geweckt: ältere Werte", L"In standby, not woken up: older values", L"En veille, non réveillé : valeurs plus anciennes", L"En reposo, sin activar: valores anteriores", L"In standby, non riattivata: valori precedenti", L"In stand-by, niet gewekt: oudere waarden", L"Stan wstrzymania, nie wybudzono: starsze wartości" }},
  /* S_R_FAKE_VENDOR */ {{ L"Möglicherweise gefälscht: Modellname von Samsung, aber PCI-Hersteller-ID {0} statt 0x144D", L"Possibly counterfeit: model name of Samsung, but PCI vendor ID {0} instead of 0x144D", L"Contrefaçon possible : nom de modèle Samsung, mais ID fournisseur PCI {0} au lieu de 0x144D", L"Posible falsificación: nombre de modelo de Samsung, pero ID de fabricante PCI {0} en lugar de 0x144D", L"Possibile contraffazione: nome del modello Samsung, ma ID produttore PCI {0} anziché 0x144D", L"Mogelijk namaak: modelnaam van Samsung, maar PCI-leveranciers-ID {0} in plaats van 0x144D", L"Możliwa podróbka: nazwa modelu Samsung, ale identyfikator producenta PCI {0} zamiast 0x144D" }},
  /* S_R_FAKE_FW */ {{ L"Möglicherweise gefälscht: Firmware {0} ist von gefälschten Samsung 990 PRO bekannt", L"Possibly counterfeit: firmware {0} is known from fake Samsung 990 PRO drives", L"Contrefaçon possible : le firmware {0} est connu sur de faux Samsung 990 PRO", L"Posible falsificación: el firmware {0} se conoce de Samsung 990 PRO falsos", L"Possibile contraffazione: il firmware {0} è noto su Samsung 990 PRO falsi", L"Mogelijk namaak: firmware {0} is bekend van valse Samsung 990 PRO-schijven", L"Możliwa podróbka: oprogramowanie {0} jest znane z fałszywych dysków Samsung 990 PRO" }},
  /* S_EV_CHANGED */ {{ L"Bewertung geändert: {0} → {1}", L"Rating changed: {0} → {1}", L"Évaluation modifiée : {0} → {1}", L"Evaluación modificada: {0} → {1}", L"Valutazione cambiata: {0} → {1}", L"Beoordeling gewijzigd: {0} → {1}", L"Zmiana oceny: {0} → {1}" }},
  /* S_EV_FAIL */ {{ L"Das Windows-Ereignisprotokoll kann nicht beschrieben werden.", L"The Windows event log cannot be written.", L"Impossible d'écrire dans le journal des événements Windows.", L"No se puede escribir en el registro de eventos de Windows.", L"Impossibile scrivere nel registro eventi di Windows.", L"Er kan niet in het Windows-gebeurtenislogboek worden geschreven.", L"Nie można zapisać w dzienniku zdarzeń systemu Windows." }},
  /* S_OP_THEME */ {{ L"Darstellung", L"Appearance", L"Apparence", L"Apariencia", L"Aspetto", L"Weergave", L"Wygląd" }},
  /* S_TH_LIGHT */ {{ L"Hell", L"Light", L"Clair", L"Claro", L"Chiaro", L"Licht", L"Jasny" }},
  /* S_TH_DARK */ {{ L"Dunkel", L"Dark", L"Sombre", L"Oscuro", L"Scuro", L"Donker", L"Ciemny" }},
  /* S_OP_POWER */ {{ L"Energie und Geräusch (APM/AAM)…", L"Power and noise (APM/AAM)…", L"Énergie et bruit (APM/AAM)…", L"Energía y ruido (APM/AAM)…", L"Energia e rumore (APM/AAM)…", L"Energie en geluid (APM/AAM)…", L"Energia i hałas (APM/AAM)…" }},
  /* S_APM */ {{ L"Energieverwaltung (APM)", L"Power management (APM)", L"Gestion de l'énergie (APM)", L"Gestión de energía (APM)", L"Gestione energetica (APM)", L"Energiebeheer (APM)", L"Zarządzanie energią (APM)" }},
  /* S_AAM */ {{ L"Geräuschverhalten (AAM)", L"Acoustic management (AAM)", L"Gestion acoustique (AAM)", L"Gestión acústica (AAM)", L"Gestione acustica (AAM)", L"Geluidsbeheer (AAM)", L"Zarządzanie hałasem (AAM)" }},
  /* S_PM_OFF */ {{ L"ausgeschaltet", L"off", L"désactivé", L"desactivado", L"disattivato", L"uitgeschakeld", L"wyłączone" }},
  /* S_PM_STANDBY */ {{ L"darf in den Ruhezustand gehen", L"may go to standby", L"mise en veille autorisée", L"puede entrar en reposo", L"può andare in standby", L"mag in stand-by gaan", L"może przejść w stan wstrzymania" }},
  /* S_PM_NOSTANDBY */ {{ L"kein Ruhezustand", L"no standby", L"pas de mise en veille", L"sin reposo", L"nessuno standby", L"geen stand-by", L"bez stanu wstrzymania" }},
  /* S_PM_RECOMMENDED */ {{ L"Empfehlung des Herstellers: {0}", L"Recommended by the manufacturer: {0}", L"Recommandé par le fabricant : {0}", L"Recomendado por el fabricante: {0}", L"Consigliato dal produttore: {0}", L"Aanbevolen door de fabrikant: {0}", L"Zalecane przez producenta: {0}" }},
  /* S_PM_SAVING */ {{ L"sparsam", L"saving", L"économe", L"ahorro", L"risparmio", L"zuinig", L"oszczędnie" }},
  /* S_PM_QUIET */ {{ L"leise", L"quiet", L"silencieux", L"silencioso", L"silenzioso", L"stil", L"cicho" }},
  /* S_PM_FAST */ {{ L"schnell", L"fast", L"rapide", L"rápido", L"veloce", L"snel", L"szybko" }},
  /* S_PM_SET */ {{ L"Übernehmen", L"Apply", L"Appliquer", L"Aplicar", L"Applica", L"Toepassen", L"Zastosuj" }},
  /* S_PM_DISABLE */ {{ L"Ausschalten", L"Turn off", L"Désactiver", L"Desactivar", L"Disattiva", L"Uitschakelen", L"Wyłącz" }},
  /* S_PM_CLOSE */ {{ L"Schließen", L"Close", L"Fermer", L"Cerrar", L"Chiudi", L"Sluiten", L"Zamknij" }},
  /* S_PM_HINT */ {{ L"Sehr niedrige APM-Werte lassen die Köpfe häufig parken und erhöhen den Verschleiß. Viele Laufwerke vergessen die Einstellung nach dem Ausschalten.", L"Very low APM values park the heads often, which adds wear. Many drives forget the setting when they are switched off.", L"Des valeurs APM très basses parquent souvent les têtes et augmentent l'usure. Beaucoup de disques oublient le réglage à l'extinction.", L"Los valores APM muy bajos aparcan los cabezales a menudo y aumentan el desgaste. Muchas unidades olvidan el ajuste al apagarse.", L"Valori APM molto bassi parcheggiano spesso le testine e aumentano l'usura. Molte unità dimenticano l'impostazione allo spegnimento.", L"Zeer lage APM-waarden parkeren de koppen vaak, wat slijtage geeft. Veel schijven vergeten de instelling na het uitschakelen.", L"Bardzo niskie wartości APM powodują częste parkowanie głowic i większe zużycie. Wiele dysków zapomina ustawienie po wyłączeniu." }},
  /* S_PM_WAIT */ {{ L"Wird eingestellt…", L"Applying…", L"Application en cours…", L"Aplicando…", L"Applicazione in corso…", L"Wordt ingesteld…", L"Ustawianie…" }},
  /* S_PM_FAIL */ {{ L"Das Laufwerk hat die Einstellung nicht übernommen.", L"The drive did not accept the setting.", L"Le disque n'a pas accepté le réglage.", L"La unidad no aceptó el ajuste.", L"L'unità non ha accettato l'impostazione.", L"De schijf heeft de instelling niet overgenomen.", L"Dysk nie przyjął ustawienia." }},
  /* S_ST_RAID */ {{ L"Für Laufwerke hinter einem RAID-Controller nicht verfügbar.", L"Not available for drives behind a RAID controller.", L"Non disponible pour les disques derrière un contrôleur RAID.", L"No disponible para unidades detrás de una controladora RAID.", L"Non disponibile per le unità dietro un controller RAID.", L"Niet beschikbaar voor schijven achter een RAID-controller.", L"Niedostępne dla dysków za kontrolerem RAID." }},
};

int g_setting = -1;
int g_lang = L_EN;

int detect_lang()
{
  switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
    case LANG_GERMAN:  return L_DE;
    case LANG_FRENCH:  return L_FR;
    case LANG_SPANISH: return L_ES;
    case LANG_ITALIAN: return L_IT;
    case LANG_DUTCH:   return L_NL;
    case LANG_POLISH:  return L_PL;
    default:           return L_EN;
  }
}

} // namespace

void set_language(int lang)
{
  g_setting = (lang >= 0 && lang < L_COUNT) ? lang : -1;
  g_lang = (g_setting >= 0) ? g_setting : detect_lang();
}

int get_language_setting() { return g_setting; }
int current_language() { return g_lang; }

const wchar_t * tr(StrId id)
{
  if (id < 0 || id >= S_COUNT)
    return L"?";
  const wchar_t * s = table[id].t[g_lang];
  return s ? s : table[id].t[L_EN];
}

const wchar_t * lang_name(int lang)
{
  static const wchar_t * const names[L_COUNT] = {
    L"Deutsch", L"English", L"Français", L"Español", L"Italiano", L"Nederlands", L"Polski" };
  return (lang >= 0 && lang < L_COUNT) ? names[lang] : L"?";
}

const char * lang_code()
{
  static const char * const codes[L_COUNT] = { "de", "en", "fr", "es", "it", "nl", "pl" };
  return codes[g_lang];
}

wchar_t thousands_sep()
{
  switch (g_lang) {
    case L_EN: return L',';
    case L_FR: case L_PL: return 0x202F; // narrow no-break space
    default: return L'.';
  }
}

wchar_t decimal_sep()
{
  return (g_lang == L_EN) ? L'.' : L',';
}
