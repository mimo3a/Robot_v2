# Feature Specification: Sichere Motorsteuerung für Robot V2

**Feature Branch**: `001-safe-motor-control`

**Created**: 2026-11-01

**Status**: Draft

**Input**: User description: "Sichere Motorsteuerung für Robot V2:"

## Clarifications

### Session 2026-11-01

- Q: Wie werden Features in Git getrennt? → A: Für jedes Feature wird ein eigener neuer Branch erstellt; dieses Feature verwendet `001-safe-motor-control`.

- Q: Soll der Roboter bei einem normalen Stopp ausrollen oder aktiv bremsen? → A: B – Motoren aktiv abbremsen.

- Q: Wann soll die aktive Bremsung enden? → A: C – Auch im Stillstand dauerhaft elektrisch bremsen.

- Q: Sind an Robot V2 bereits Encoder an beiden Antriebsrädern angeschlossen? → A: A – Beide Motoren besitzen Encoder; spätere Präzisierung: rechts angeschlossen und getestet, links Anschluss geplant und unbestätigt.

- Q: Sollen die bisherigen Zeitgrenzen als erste Anforderungen gelten? → A: A – Reaktion und Bremsbeginn binnen 100 ms, Fahrbefehlsablauf nach 500 ms, Deaktivierung spätestens 600 ms nach letztem gültigen Fahrbefehl, Zustandsmeldung binnen 200 ms; Prüfung vor Fahrtests bleibt erforderlich.

- Q: Bedeutet dauerhaftes Bremsen einen eingeschalteten elektrischen Bremszustand oder aktive Positionshaltung gegen Wegrollen? → A: A – Der elektrische Bremszustand bleibt eingeschaltet; aktive Positionshaltung ist nicht Bestandteil des Features.

- Hardwareergänzung des Nutzers: Zwei BTS7960/IBT-2, je ein JGB37-520-Motor. Links A/C1 an PA15 (TIM2_CH1), B/C2 an PB3 (TIM2_CH2), geplant und noch nicht bestätigt. Rechts A/C1 an PB6 (TIM4_CH1), B/C2 an PB7 (TIM4_CH2), angeschlossen und getestet, etwa 1320 Zählschritte je Abtriebsumdrehung. 12 V ist bisher besprochen, tatsächliche Versorgung unbestätigt.

- Q: Каковы согласованные пределы hang recovery и применения пары команд? → A: Все EN PD0–PD3 Low не позднее 200 ms от последнего завершённого исправного control cycle, включая DISABLED; physical TIM1/TIM3 skew <=1 ms, emergency disable не ждёт timer sync; IWDG32/79 остаётся кандидатом.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Sicher einschalten und stoppen (Priority: P1)

Als Bediener möchte ich den Roboter einschalten und jederzeit seine Motoransteuerung
aktiv abbremsen können, ohne dass er selbstständig anfährt.

**Why this priority**: Unbeabsichtigter Antrieb muss vor jeder Fahrfunktion verhindert werden.

**Independent Test**: Einschalten, Neustart und wiederholte Stoppanforderungen ohne Fahrbefehle
prüfen; ohne Stoppbefehl bleiben beide Antriebe deaktiviert. Normales Bremsen zusätzlich aus einem beaufsichtigten Testlauf und im Stillstand prüfen.

**Acceptance Scenarios**:

1. **Given** ausgeschalteter Roboter, **When** Einschalten oder Neustart erfolgt,
   **Then** bleiben beide Antriebe während der Initialisierung deaktiviert; nach Betriebsbereitschaft darf nur ein neuer gültiger MOVE Fahrantrieb oder ein expliziter gültiger STOP den elektrischen Bremszustand aktivieren.
2. **Given** aktive Ansteuerung beider Motoren, **When** ein Stopp angenommen wird,
   **Then** beginnt für beide Antriebe innerhalb von 100 ms die aktive Bremsung und ihre Fahr-Sollwerte sind null.
3. **Given** gestoppter Roboter, **When** Stopp mehrfach angefordert wird,
   **Then** bleibt die elektrische Bremse auch im Stillstand aktiv; wiederholte Stopps unterbrechen sie nicht und erzeugen keinen Fahrantrieb.
4. **Given** Fehler beim Start der Steuerung, **When** Betriebsbereitschaft nicht erreicht wird,
   **Then** bleiben beide Antriebe deaktiviert und es wird keine Fahrbereitschaft gemeldet.

### User Story 2 - Beide Motoren gezielt ansteuern (Priority: P2)

Als Bediener möchte ich für das linke und rechte Rad getrennte Richtung und Antriebsstärke
vorgeben, damit kontrollierte Fahrversuche möglich sind.

**Why this priority**: Gezielte Fahrversuche schaffen die Grundlage für die spätere Navigation.

**Independent Test**: Bei gesichertem Roboter beide Antriebe einzeln und gemeinsam mit null,
positiven und negativen Sollwerten prüfen; ungültige Anforderungen gezielt einspeisen.

**Acceptance Scenarios**:

1. **Given** betriebsbereite Steuerung, **When** ein frischer gültiger Befehl ankommt,
   **Then** werden beide angeforderten Sollwerte innerhalb von 100 ms übernommen.
2. **Given** ein Rad soll stehen, **When** sein Sollwert null beträgt,
   **Then** bleibt dessen Antrieb deaktiviert, unabhängig vom anderen Rad.
3. **Given** aktive Fahrt, **When** ein Richtungswechsel angefordert wird,
   **Then** wird der betroffene Antrieb vor Gegenrichtung deaktiviert; gegenläufige
   Ansteuerungen sind zu keinem Zeitpunkt gleichzeitig aktiv.
4. **Given** aktive Fahrt, **When** ein unvollständiger, inkompatibler oder außerhalb des
   Bereichs liegender Befehl eintrifft, **Then** wird er vollständig verworfen, kein Rad
   teilweise aktualisiert und die Gültigkeit des letzten gültigen Befehls nicht verlängert.

### User Story 3 - Bei Ausfall sicher bleiben (Priority: P1)

Als Bediener möchte ich, dass der Roboter bei ausbleibenden Befehlen oder einem Steuerungsfehler
seinen Antrieb abschaltet, auch wenn die obere Steuerung nicht mehr reagiert.

**Why this priority**: Ein Ausfall darf keinen zeitlich unbegrenzten Fahrbefehl hinterlassen.

**Independent Test**: Während eines beaufsichtigten Testlaufs Befehle unterbrechen, Fehler
auslösen und Neustarts beider Steuerungsebenen getrennt prüfen.

**Acceptance Scenarios**:

1. **Given** Fahrt mit gültigen Befehlen, **When** 500 ms lang kein neuer gültiger Fahrbefehl
   angenommen wurde, **Then** sind beide Antriebe spätestens nach insgesamt 600 ms seit dem
   letzten gültigen Fahrbefehl deaktiviert.
2. **Given** aktive Fahrt, **When** ein fataler Steuerungsfehler erkannt wird,
   **Then** werden beide Antriebe innerhalb von 100 ms deaktiviert und der Fehler verriegelt.
3. **Given** Kommunikationsstopp oder Neustart einer Ebene, **When** die Verbindung zurückkehrt,
   **Then** lösen alte oder gepufferte Befehle keine Bewegung aus; ein frischer Befehl aus
   der neu bestätigten Verbindung ist erforderlich.
4. **Given** verriegelter Fehler, **When** normale Fahrbefehle eintreffen,
   **Then** bleibt der Antrieb gesperrt, bis eine bewusste Rücksetzung nach Beseitigung der
   Ursache erfolgt; auch danach ist ein neuer gültiger Fahrbefehl erforderlich.

### User Story 4 - Zustand und Encoder nachvollziehen (Priority: P2)

Als Bediener möchte ich Sollwerte, Freigabezustand, Stoppursache und Encoderwerte beider Antriebsräder
unterscheiden können, damit Fahrversuche auswertbar sind.

**Why this priority**: Beobachtbare Zustände verhindern die Verwechslung von Befehl und Bewegung.

**Independent Test**: Beide Encoder einzeln und gleichzeitig von Hand in beide Richtungen drehen und Anzeigen mit
unabhängig beobachteter Richtung, Zählerüberlauf und Stillstand vergleichen.

**Acceptance Scenarios**:

1. **Given** Vorwärts- oder Rückwärtsdrehung, **When** Encoderwerte erfasst werden,
   **Then** stimmen Vorzeichen und Zähländerung mit der dokumentierten Konvention überein,
   auch bei Zählerüberlauf in beiden Richtungen.
2. **Given** fehlender oder veralteter Messwert, **When** Rückmeldung ausgegeben wird,
   **Then** sind Ungültigkeit und Alter erkennbar; ein fehlender Wert erscheint nicht als
   bestätigter Stillstand.
3. **Given** ein Stopp oder Fehler, **When** der Bediener den Zustand abfragt,
   **Then** sind Sollwerte, Freigabe und Stoppursache innerhalb von 200 ms aktualisiert;
   eine Antriebsfreigabe allein wird nicht als gemessene Bewegung dargestellt.

### Edge Cases

- Gleichzeitiger Stopp und Fahrbefehl: Stopp gewinnt; der konkurrierende Fahrbefehl wird verworfen.
- Dauerhaft aktive Bremse im Stillstand: wiederholter Stopp oder Verlust der Verbindung löst sie nicht; ein fataler Fehler oder Neustart deaktiviert die Antriebe. Ohne Versorgung ist keine elektrische Haltewirkung zugesichert.
- Exakt -100 %, 0 % und +100 % sowie Werte knapp außerhalb des zulässigen Bereichs.
- Wiederholte, verspätete, umsortierte oder beschädigte Befehle verlängern keine Fahrfreigabe.
- Neustart bei drehenden Rädern: keine automatische Freigabe; Nachlauf ist kein neuer Fahrbefehl.
- Ein einzelner ungültiger Radwert verwirft den gesamten Fahrbefehl.
- Beide Encoder drehen gleichzeitig in unterschiedlichen Richtungen; Ein erkannter Erfassungsfehler eines Encoders darf keine Rückmeldung des anderen Rads überschreiben.
- Encoderüberlauf in beide Richtungen; Überschreitung der eindeutig auswertbaren Zähländerung
  wird als ungültige Messung gekennzeichnet statt als gültige Position fortgeschrieben.
- Diagnoseausgabe blockiert oder obere Ebene ist ausgelastet: Abschaltgrenzen gelten weiterhin.
- Fehler vor vollständiger Initialisierung und Fehler während der Bewegung.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Das System MUSS beide Antriebe beim Einschalten, Neustart und während fehlender
  Betriebsbereitschaft deaktiviert halten; automatische Startdemonstrationen sind ausgeschlossen.
- **FR-002**: Ein Fahrbefehl MUSS getrennte vorzeichenbehaftete Sollwerte für links und rechts
  enthalten: -100 % bis +100 %, positiv vorwärts, negativ rückwärts, null deaktiviert.
  Prozent beschreibt Antriebsstärke, nicht garantierte Raddrehzahl oder Fahrgeschwindigkeit.
- **FR-003**: Das System MUSS Befehle vollständig auf Bereich, Vollständigkeit, Kompatibilität
  und Frische prüfen. Ungültige Befehle dürfen keinen Sollwert und keine Ablaufzeit verändern.
- **FR-004**: Neue gültige Fahrbefehle MÜSSEN innerhalb von 100 ms wirksam werden. Stopp MUSS
  Vorrang haben, beide Fahr-Sollwerte löschen und innerhalb von 100 ms eine aktive Bremsung beider Motoren beginnen. Der elektrische Bremszustand MUSS auch im Stillstand ohne automatische Zeitabschaltung eingeschaltet bleiben; dies bedeutet keine aktive Positionsregelung oder garantierte Haltekraft gegen Wegrollen. Er bleibt eingeschaltet, bis ein neuer gültiger Fahrbefehl angenommen wird. Ein Neustart, fataler Fehler oder Befehlsablauf während der Fahrt MUSS weiterhin gemäß FR-001, FR-006 und FR-008 deaktivieren. Die einmal angenommene Stoppanforderung selbst läuft nicht nach 500 ms ab.
- **FR-005**: Ein Rad mit Sollwert null MUSS deaktiviert sein. Richtungswechsel MÜSSEN über
  einen deaktivierten Zustand erfolgen; gegenläufige Ansteuerungen dürfen nicht überlappen.
- **FR-006**: Ein bewegungsanfordernder Fahrbefehl MUSS nach 500 ms ohne gültige Erneuerung ablaufen. Beide Antriebe
  MÜSSEN spätestens 600 ms nach dem letzten gültigen Fahrbefehl deaktiviert sein.
- **FR-007**: Nach Kommunikationsunterbrechung oder Neustart MUSS vor neuer Bewegung eine frische
  Verbindung bestätigt und ein neuer gültiger Fahrbefehl angenommen werden. Alte Befehle sind
  zurückzuweisen. Ein expliziter Stopp verwirft zuvor ausstehende Fahrbefehle ebenfalls.
- **FR-008**: Erkannte fatale Fehler einschließlich fehlgeschlagener Initialisierung und
  fehlgeschlagener Bereitstellung notwendiger Steuerungsressourcen MÜSSEN die Antriebe sperren.
  Bei aktiven Antrieben MUSS die Abschaltung binnen 100 ms nach Fehlererkennung erfolgen,
  unabhängig von oberer Ebene, normalem Ablauf und Diagnoseausgabe.
- **FR-009**: Ein verriegelter Fehler MUSS erst nach Beseitigung seiner Ursache durch bewusste
  Rücksetzung oder Neustart aufgehoben werden können. Rücksetzung allein darf nicht anfahren.
- **FR-010**: Rückmeldungen MÜSSEN Betriebszustand, angenommene Sollwerte je Rad, Freigabe je
  Antrieb, Bremszustand je Rad, Stopp-/Fehlerursache und Verbindungszustand unterscheiden und binnen 200 ms nach
  einer Zustandsänderung verfügbar sein, solange Steuerungs- und Kommunikationsaufgabe sowie Rückmeldekanal funktionsfähig sind. Bei fatalen CPU-/Systemfehlern hat die Abschaltung Vorrang; eine UART-Fehlermeldung ist nicht garantiert. Der Fehlergrund MUSS vor dem nicht zurückkehrenden Fehlerhalt nach Möglichkeit ohne Warteoperation debuggerlesbar abgelegt werden.
- **FR-011**: Für die Encoder beider Antriebsräder MÜSSEN jeweils getrennt Zähländerung, relative Position,
  Richtung, Messalter und Gültigkeit verfügbar sein. Die relative Position beginnt je Neustart
  bei null. Erkennbarer Erfassungsfehler oder Ungültigkeit eines Encoders MUSS dem zugehörigen Rad zugeordnet werden und darf nicht durch erfundene Messwerte oder Werte des anderen Rads ersetzt werden.
- **FR-012**: Encoderwerte MÜSSEN in Zählschritten mit dokumentierter Radzuordnung und
  Vorzeichenkonvention angegeben werden. Überläufe in beiden Richtungen sind innerhalb einer
  dokumentierten eindeutigen Messgrenze korrekt auszuwerten; außerhalb gilt die Messung als
  ungültig. Die eindeutige Messgrenze MUSS durch maximale Abtastlücke und nachgewiesene maximale Impulsrate abgesichert werden; mehrere unbemerkte Überläufe sind aus zwei Zählerständen allein nicht erkennbar. Rückmeldungen mit Messalter über 100 ms sind als veraltet zu kennzeichnen.
- **FR-013**: Die untere Steuerung MUSS Motorgrenzen und Abschaltungen lokal durchsetzen;
  Befehle der oberen Ebene dürfen diese nicht umgehen.
- **FR-014**: Vor powered Fahrtests MÜSSEN tatsächliche Verdrahtung, Konfiguration und
  Dokumentation abgeglichen sowie ein vom normalen Fahrbefehl unabhängiges Abschalten der
  Motorversorgung möglich sein. Aktive Bremsung, deaktivierter Antrieb und gemessener mechanischer Stillstand MÜSSEN getrennt beobachtet werden; Bremsbeginn allein bestätigt keinen Stillstand.

- **FR-015**: При потере подтверждённого прогресса управления все четыре EN PD0–PD3 ДОЛЖНЫ перейти и удерживаться в Low (DISABLED) не позднее 200 ms от последнего завершённого исправного цикла управления. В 200 ms входят timeout IWDG и вся задержка до фактического снятия EN; при reset Low обеспечивают внешние pull-downs. Прогресс подтверждается завершённым исправным control cycle, включая штатный DISABLED; refresh без прогресса из ISR/отдельной задачи запрещён. Аварийное снятие EN НЕ ДОЛЖНО ждать согласованного обновления TIM1/TIM3. Конкретная конфигурация IWDG выбирается после проверки LSI, startup и worst-case shutdown; prescaler32/reload79 — только кандидат.
- **FR-016**: Физическое применение принятой пары изменений на выходных PWM/EN сигналах TIM1/TIM3 ДОЛЖНЫ иметь разницу не более 1 ms. Измерять реальные сигналы, а не записи регистров; software acceptance пары остаётся неделимым. Ограничение не гарантирует одновременную механическую реакцию колёс и не задерживает аварийное отключение. Для двух изменяемых колёс tL/tR — начало первого полного PWM периода с новым committed duty/direction либо переход EN, устанавливающий новый режим. Проверять парные стадии inhibit/commit/enable, когда применимы; неизменяемое колесо не создаёт искусственную задержку.
### Key Entities *(include if feature involves data)*

- **Fahrbefehl**: Zusammengehörige Rad-Sollwerte, Frische-/Reihenfolgeinformation,
  Verbindungszuordnung und begrenzte Gültigkeit.
- **Antriebszustand**: Betriebsbereitschaft, Sollwert, Freigabe und Bremszustand je Rad sowie Stoppursache. Elektrisch gebremst und vollständig deaktiviert sind unterschiedliche Zustände.
- **Fehlerzustand**: Erkannte Ursache, Verriegelung und Voraussetzung für bewusste Rücksetzung.
- **Encoder-Rückmeldung**: Radzuordnung, relative Position und Änderung in Zählschritten,
  Richtung, Messalter und Gültigkeit.
- **Verbindungszustand**: Ob Befehle einer bestätigten aktuellen Verbindung zugeordnet werden
  können und wann zuletzt ein gültiger Fahrbefehl angenommen wurde.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Bei jeweils 20 Einschalt- und Neustartversuchen bleiben beide Antriebe ohne
  neuen gültigen MOVE oder expliziten gültigen STOP nach Betriebsbereitschaft durchgehend deaktiviert. Ein gesonderter STOP-vor-erster-Fahrt-Prüffall aktiviert erst nach Betriebsbereitschaft ausschließlich BRAKE ohne Fahrimpuls (FR-001, FR-004, FR-007, FR-009).
- **SC-002**: In 20 normalen Stoppversuchen beginnt die aktive Bremsung beider Motoren binnen 100 ms. In 20 Versuchen mit erkanntem fatalem Fehler sind beide Antriebe binnen 100 ms deaktiviert; 20 Befehlsabbrüche führen
  spätestens 600 ms nach dem letzten gültigen Befehl zur Abschaltung (FR-004, FR-006, FR-008).
- **SC-003**: Alle geprüften gültigen Grenzwerte und Einzelradbefehle werden binnen 100 ms
  korrekt übernommen; alle ungültigen, alten und inkompatiblen Testbefehle werden ohne
  Teilübernahme oder Verlängerung der Gültigkeit verworfen (FR-002 bis FR-005).
- **SC-004**: In je 20 Verbindungswiederherstellungen und Rücksetzungen erfolgt kein Anfahren
  durch gespeicherte Befehle; jeder neue Start erfordert einen frischen gültigen Befehl.
  Bei gleichzeitigen Stopp-/Fahrbefehlen beginnt stets die Bremsung; der Fahrbefehl wird verworfen (FR-004, FR-007, FR-009).
- **SC-005**: Bei 20 Richtungswechseln pro Rad überlappen gegenläufige Ansteuerungen nie.
  Nullbefehle deaktivieren stets den betroffenen Antrieb (FR-005). Nach einem expliziten Stopp bleibt in 20 Versuchen die elektrische Bremse jeweils mindestens 60 Sekunden im Stillstand ohne Unterbrechung aktiv; ein neuer gültiger Fahrbefehl beendet sie kontrolliert (FR-004). Die 60 Sekunden sind ein Prüfintervall, keine automatische Abschaltzeit.
- **SC-006**: Für jedes der beiden Räder liefern Encoder-Prüffälle für Stillstand, beide Richtungen, beide Überlaufrichtungen,
  veraltete Werte und beobachtbar überschrittene Messgrenzen vollständig die erwartete Gültigkeit,
  Richtung und Zähländerung; fehlende Messwerte werden nie als gemessene null ausgegeben
  (FR-011, FR-012). Bei gleichzeitiger unterschiedlicher Drehung beider Räder bleiben Zuordnung und Zählwerte unabhängig; Ein erkennbarer Erfassungsfehler eines Encoders kennzeichnet nur dessen Messung als ungültig. Ein bloßes Ausbleiben von Impulsen beweist weder Kabelbruch noch Stillstand.
- **SC-007**: Solange Steuerungsaufgabe, Kommunikationsaufgabe und Rückmeldekanal funktionsfähig sind, sind Zustandswechsel binnen 200 ms mit zutreffender Stoppursache und Freigabe verfügbar. Bei fatalen CPU-/Systemfehlern ist keine UART-Meldung erforderlich; nach Möglichkeit wird der Fehlergrund vor dem Fehlerhalt debuggerlesbar abgelegt. Die elektrische Abschaltung MUSS unabhängig von Diagnose, ausgelasteter/getrennter oberer Ebene und Fehlerhalt ihre Fristen einhalten (FR-008, FR-010, FR-013).
- **SC-008**: Vor jedem powered Testlauf sind Verdrahtungsabgleich und unabhängige
  Abschaltmöglichkeit dokumentiert; Ergebnisse unterscheiden aktive Bremsung, Antriebsabschaltung und mechanischen Stillstand
  ausdrücklich (FR-014).

- **SC-009**: При G0 и повторно под согласованной powered нагрузкой проверены control-task freeze, IRQ-off hang и missing refresh: во всех случаях PD0–PD3 фактически Low не позднее 200 ms от последнего исправного control cycle; reset не возобновляет движение или BRAKE автоматически. Отдельно проверены поддержание watchdog в штатном DISABLED, минимальное startup/refresh окно и maximum expiry+reset+EN-disable с применимыми LSI границами. Требуются трассы/расчёт; конфигурация32/79 не считается прошедшей без них (FR-015).
- **SC-010**: Для принятых парных изменений duty/direction/DISABLED/BRAKE измеренный |tL-tR| <=1 ms на фактических MCU PWM/EN сигналах, включая применимые парные стадии перехода, сначала без motor power и повторно в согласованном powered/load тесте. При fault внутри staged update все PD0–PD3 отключаются приоритетно, без ожидания второй стадии; механическое совпадение реакции не требуется (FR-016, FR-008).
## Assumptions

- Jedes Feature wird auf einem eigenen neuen Git-Branch bearbeitet. Für diese Spezifikation
  ist `001-safe-motor-control` angelegt; die Feature-Zuordnung bleibt unabhängig davon unter
  `Robot_v2/specs/001-safe-motor-control` gespeichert.
- Der knappe Nutzerauftrag übernimmt den unmittelbar zuvor besprochenen Umfang. Ziel ist
  die sichere Basissteuerung beider Motoren von Robot V2, nicht die vollständige Navigation.
- Die untere Ebene ist das STM32F407 Discovery Board; der Raspberry Pi 5 ist die spätere
  obere Befehlsquelle. Eine kontrollierte Testquelle darf die obere Ebene für diese Funktion
  vertreten. Transportwahl, vollständige Raspberry-Pi-Anwendung, Kamera, KI, Karten,
  Navigation und externe Fernbedienung sind nicht Bestandteil dieser Funktion.
- Die logische Befehls-/Rückmeldeschnittstelle und ihre Fehlerfälle gehören zum Umfang.
  Konkreter Transport und Nachrichtenkodierung werden im Plan entschieden.
- Die Zeitziele 100 ms Reaktion/Bremsbeginn, 500 ms Befehlslaufzeit, maximal 600 ms bis zur Deaktivierung nach letztem gültigen Fahrbefehl und 200 ms Zustandsrückmeldung sind vom Nutzer bestätigte erste Anforderungen. Sie sind vor powered Tests anhand des realen Roboters zu
  bewerten und bei Bedarf in der Spezifikation zu verschärfen; sie sind kein Nachweis einer
  zulässigen Bremsstrecke oder einer sicherheitszertifizierten Not-Halt-Funktion.
- Eine erkannte Kommunikationsunterbrechung während der Fahrt deaktiviert die Antriebe innerhalb der
  100-ms-Reaktionsgrenze; ohne separates Unterbrechungssignal gilt die Befehlsablaufgrenze.
- Ein expliziter normaler Stopp MUSS aktiv bremsen und diesen Zustand auch im Stillstand zeitlich unbegrenzt halten, solange die Steuerung fehlerfrei versorgt ist. Ein neuer gültiger Fahrbefehl darf ihn kontrolliert verlassen. Eine spätere Kommunikationsunterbrechung allein hebt die bereits aktive Bremse nicht auf; Neustart und fatale Fehler führen weiterhin zum Deaktivieren. Ein Null-Sollwert für ein einzelnes Rad deaktiviert dieses weiterhin gemäß FR-005. Bei fatalen Fehlern und Ablauf eines bewegungsanfordernden Fahrbefehls gilt weiterhin Deaktivieren. Drehzahlregelung, aktive Positionshaltung gegen Wegrollen, Hinderniserkennung und zertifizierter Not-Halt sind nicht im Umfang.
- Verfassung v2.0.0 unterscheidet normalen persistenten Bremsstopp von Deaktivierung bei Fehler, Reset und Fahrbefehlsablauf. Die tatsächliche Eignung von Treibern, Motoren und Versorgung einschließlich Strom- und Temperaturgrenzen MUSS vor powered Abnahme nachgewiesen werden; bei fehlender Eignung ist die Anforderung vor Umsetzung erneut zu klären.
- Beide Motoren besitzen Encoder. Laut präzisierter Nutzerangabe ist rechts PB6/PB7 angeschlossen und getestet (etwa 1320 Zählschritte pro Abtriebsumdrehung). Links ist PA15/PB3 vorgesehen, Anschluss und Funktion sind noch unbestätigt. Beide Encoderpfade gehören zur Umsetzung; der linke muss vor powered Tests angeschlossen und geprüft werden. Die rechte Zählskalierung darf nicht ungeprüft für links übernommen werden. Zusätzliche Sensoren und encoderbasierte Motor-Ausfall-/Blockadeerkennung bleiben außerhalb des Umfangs.
- Die bisherige Verdrahtungsdokumentation ist widersprüchlich. Ihre Korrektur und die Prüfung
  von Reset-Freigabepegeln sind notwendige Voraussetzungen für powered Tests dieses Features.
- Das folgende Zustandsmodell ist verbindlich. Ein verriegelter Fehler benötigt Neustart; Verbindungsaufbau allein erzeugt keinen Fahrantrieb.

| Ausgang / Ereignis | Folgezustand / Wirkung |
|--------------------|-----------------------|
| Einschalten oder Reset | INIT_DISABLED; beide Antriebe deaktiviert |
| Initialisierung erfolgreich | READY_DISABLED; beide Antriebe bleiben deaktiviert |
| Gültiger STOP in READY_DISABLED, DRIVE, BRAKE oder LINK_DISABLED bei bestätigter aktueller Verbindung | BRAKE ohne Fahrantrieb; auch vor der ersten Fahrt zulässig |
| Frischer gültiger MOVE in READY_DISABLED, DRIVE, BRAKE oder LINK_DISABLED bei bestätigter aktueller Verbindung | DRIVE bei mindestens einem Nichtnullwert; Nullrad deaktiviert; bei beiden null READY_DISABLED |
| Verbindungsverlust oder Fahrbefehlsablauf in DRIVE | LINK_DISABLED; beide Antriebe deaktiviert |
| Verbindungsverlust nach angenommenem STOP | BRAKE bleibt bestehen; Verbindung wird ungültig |
| Erneuter Verbindungsaufbau | Kein Fahrantrieb; neue Bewegung benötigt einen frischen gültigen MOVE |
| Fataler Fehler in beliebigem Zustand | FAULT_DISABLED; deaktivieren und verriegeln |

STOP und MOVE vor Betriebsbereitschaft oder im verriegelten Fehlerzustand werden verworfen.


## Repository Review 2026-11-01

Git root is C:/RaspberryPI/Robot_v2; STM32/Spec Kit root is its Robot_v2/ subdirectory.
All filesystem paths in planning/tasks are Git-root-relative with Robot_v2/ prefix; document
links remain relative to their file. Spec Kit feature.json deliberately stays project-local.
Both motor pin maps are confirmed by code and reported tested by the maintainer; preserve
10 kHz PWM, TIM6 and LEFT_MOTOR_TEST=0 in normal builds. This is baseline evidence, not
completion of the new feature acceptance tests. See review.md for documentary contradictions.

Atomic paired-wheel acceptance means no partial acceptance of requested wheel values. It does
not claim simultaneous physical edges from independent TIM1/TIM3. The maintainer approved physical signal skew <=1 ms; verify it by instrumented output traces before final target acceptance, not by register-write timestamps.

The approved STOP/BRAKE/fault policy is unchanged under constitution v2.0.0. The one-time open ticket
lives 100 ms (movement tickets were removed 2026-12-16, see contracts/motor-link.md), MOVE lease 500 ms, current command/telemetry cadence 10 Hz, operational feedback <=200 ms.
D-WDG (<=200 ms total to all EN PD0-PD3 Low) and D-SKEW (<=1 ms physical output skew) are approved target requirements, awaiting implementation and measurement. The proposed 20 Hz MOVE remains an unapproved D-RATE alternative. D-GATE: the owner approved the limited open-loop G1 on 2026-12-24.
No claim is made that command expiry works when its control task does not execute. Implement and verify the approved independent recovery requirement FR-015; preserve the <=100 ms requirement after detected fatal fault separately.

Both encoders and verified sampling bounds remain required for full powered system acceptance
G2. G0 manual encoder/output checks need neither a completed UART protocol nor RNG. The
limited G1 (rules in contracts/hardware.md, section G1) is only for the first motor runs in T045 and the measurements in T046:
one wheel in the air, laboratory supply with current limit, at most 20 % duty and 2 s per run.
It needs the checks of T044 first, is distinct from acceptance and closes no full-system criterion.
