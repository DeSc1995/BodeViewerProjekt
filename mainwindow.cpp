#include "mainwindow.h"
#include "ui_mainwindow.h"

// Standardbibliotheken
#include <cmath>        // Für mathematische Funktionen wie pow, log10, M_PI
#include <complex>      // Für die Verwendung von std::complex<double>
#include <stdexcept>    // Für Standard-Ausnahmebehandlung (Exceptions)
#include <limits>       // Für numerische Grenzwerte wie NaN und unendlich

// Qt-Bibliotheken
#include <QVector>
#include <QString>
#include <QStringList>
#include <QRegularExpression>
#include <QFileDialog>
#include <QDir>
#include <QSharedPointer>
#include <QDebug>
#include <QPair>

// Definiert die Anzahl der zu berechnenden Punkte für das Diagramm.
const int NUM_POINTS = 200;

// Implementierung des Konstruktors
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    this->setWindowTitle("Bode-Diagramm Viewer");

    // Konfiguriert den Tooltip mit Eingabeanweisungen für den Benutzer.
    this->ui->labelInfoHint->setToolTip(
        "Hinweis zur Eingabe der Übertragungsfunktion:\n\n"
        "Geben Sie bitte die Koeffizienten für das Zähler- und Nennerpolynom getrennt in die jeweiligen Felder ein.\n\n"
        "Format:\n"
        "  • Höchste Potenz von 's' zuerst, dann absteigend bis zum konstanten Term (s⁰).\n"
        "  • Trennen Sie die einzelnen Koeffizienten durch Leerzeichen oder Komma.\n"
        "  • Fehlende Potenzen müssen mit einer 0 als Koeffizient angegeben werden (z.B. für s² + 1 -> 1 0 1).\n\n"
        "Beispiel:\n"
        "  Für die Funktion G(s) = (2s + 4) / (s² + 5s + 6)\n"
        "  Geben Sie ein:\n"
        "    Zähler:  2 4\n"
        "    Nenner:  1 5 6\n\n"
        "WICHTIG:\n"
        "  Übertragungsfunktionen mit Klammern (faktorisierte Form) oder Parametern (wie K, T, ωn, δ) müssen vor der Eingabe\n"
        "  manuell in die Polynomform (durch Ausmultiplizieren bzw. Einsetzen der Werte) umgewandelt werden!"
        );
}


// Implementierung des Destruktors
MainWindow::~MainWindow()
{
    delete ui;
}

// Parst die Koeffizienten aus dem Eingabe-String des Benutzers.
QVector<double> MainWindow::parseCoefficients(const QString& input) {
    QVector<double> coeffs;
    QString cleanedInput = input.trimmed(); // Entfernt führende/folgende Leerzeichen

    if (cleanedInput.isEmpty()) {
        throw std::invalid_argument("Koeffizienten-Eingabe ist leer.");
    }

    // Ersetzt Kommas, um eine flexible Eingabe zu ermöglichen
    cleanedInput.replace(',', ' ');
    // Regular Expression wird verwendet, um eine variable Anzahl von Leerzeichen als Trennzeichen zu behandeln.
    QStringList parts = cleanedInput.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

    if (parts.isEmpty()) {
        throw std::invalid_argument("Keine gültigen Koeffizienten-Teile gefunden nach Trennung.");
    }

    bool ok;

    // Konvertiert die einzelnen Koeffizienten-Strings in Zahlen.
    for (int i = 0; i < parts.size(); ++i) {
        const QString& part = parts.at(i);
        double coeff = part.toDouble(&ok);
        if (!ok) {
            // Löst eine Ausnahme aus, wenn ein Teilstring nicht in eine Zahl konvertiert werden kann.
            throw std::invalid_argument(QString("Ungültiger Koeffizient gefunden: '%1'").arg(part).toStdString());
        }
        coeffs.append(coeff);
    }

    if (coeffs.isEmpty()) {
        throw std::invalid_argument("Keine gültigen Koeffizienten extrahiert.");
    }

    return coeffs;
}

// Formatiert einen Vektor von Koeffizienten in einen lesbaren Polynom-String.
QString MainWindow::formatPolynomial(const QVector<double>& coeffs) {
    if (coeffs.isEmpty()) {
        return "";
    }

    QString result = "";
    int degree = coeffs.size() - 1;
    bool firstTerm = true;

    for (int i = 0; i <= degree; ++i) {
        double coeff = coeffs[i];
        int power = degree - i;

        if (std::abs(coeff) < 1e-9) { // Ignoriere Terme mit sehr kleinen Koeffizienten
            continue;
        }

        double absCoeff = std::abs(coeff);

        // Behandelt das Vorzeichen: Kein '+' beim ersten Term, ansonsten " + " oder " - ".
        if (firstTerm) {
            if (coeff < 0) {
                result += "-";
            }
        } else {
            if (coeff > 0) {
                result += " + ";
            } else {
                result += " - ";
            }
        }

        bool coeffIsOne = (std::abs(absCoeff - 1.0) < 1e-9);
        bool printCoeff = true;

        if (coeffIsOne && power > 0) {
            printCoeff = false; // Koeffizient "1" wird bei Potenzen > 0 weggelassen
        }

        if(printCoeff) {
            result += QString::number(absCoeff, 'g', 6);
        }

        if (power > 0) {
            if (printCoeff && !coeffIsOne) {
                result += "*";
            }
            result += "s";
            if (power > 1) {
                // Verwendung von Unicode-Superkript-Zeichen für eine verbesserte Lesbarkeit des Polynoms.
                switch (power) {
                case 2: result += QStringLiteral("²"); break;
                case 3: result += QStringLiteral("³"); break;
                case 4: result += QStringLiteral("⁴"); break;
                case 5: result += QStringLiteral("⁵"); break;
                default:
                    result += "^" + QString::number(power);
                    break;
                }
            }
        }
        firstTerm = false;
    }

    if (result.isEmpty()) {
        return "0";
    }

    return result;
}

// Berechnet die Amplituden- und Phasenränder durch Interpolation der Frequenzgangdaten.
StabilityInfo MainWindow::calculateStabilityMargins(
    const QVector<double>& freq,
    const QVector<double>& amplitude_dB,
    const QVector<double>& phase_original_deg)
{
    StabilityInfo result;
    bool found_0dB_crossing = false;
    bool found_180deg_crossing = false;

    for (int i = 1; i < freq.size(); ++i)
    {
        if (qIsNaN(freq[i-1]) || qIsNaN(freq[i]) ||
            qIsNaN(amplitude_dB[i-1]) || qIsNaN(amplitude_dB[i]) ||
            qIsNaN(phase_original_deg[i-1]) || qIsNaN(phase_original_deg[i])) {
            continue;
        }

        // Suche nach Amplitudendurchtrittsfrequenz (0 dB) für den Phasenrand
        if (!found_0dB_crossing && amplitude_dB[i-1] >= 0.0 && amplitude_dB[i] < 0.0)
        {
            double y1 = amplitude_dB[i-1];
            double y2 = amplitude_dB[i];
            double log_f1 = log10(freq[i-1]);
            double log_f2 = log10(freq[i]);

            if (std::abs(y2 - y1) > 1e-12) {
                // Lineare Interpolation, um die exakte Durchtrittsfrequenz zwischen den Datenpunkten zu finden.
                double y_diff = y2 - y1;
                double log_f_diff = log_f2 - log_f1;
                double log_freq_0dB = log_f1 - (y1 * log_f_diff / y_diff);
                result.freq0dB = pow(10.0, log_freq_0dB);

                double phase1 = phase_original_deg[i-1];
                double phase2 = phase_original_deg[i];
                result.phaseAt0dB = phase1 + (phase2 - phase1) * (log_freq_0dB - log_f1) / log_f_diff;

                result.phaseMarginDeg = 180.0 + result.phaseAt0dB;
                found_0dB_crossing = true;
            }
        }

        // Suche nach Phasendurchtrittsfrequenz (-180°) für den Amplitudenrand
        if (!found_180deg_crossing && phase_original_deg[i-1] >= -180.0 && phase_original_deg[i] < -180.0)
        {
            double y1 = phase_original_deg[i-1];
            double y2 = phase_original_deg[i];
            double log_f1 = log10(freq[i-1]);
            double log_f2 = log10(freq[i]);

            if (std::abs(y2 - y1) > 1e-12) {
                // Lineare Interpolation, um die exakte Durchtrittsfrequenz zwischen den Datenpunkten zu finden.
                double y_diff = y2 - y1;
                double log_f_diff = log_f2 - log_f1;
                double log_freq_180deg = log_f1 + (-180.0 - y1) * log_f_diff / y_diff;
                result.freq180deg = pow(10.0, log_freq_180deg);

                double amp1 = amplitude_dB[i-1];
                double amp2 = amplitude_dB[i];
                result.ampAt180deg = amp1 + (amp2 - amp1) * (log_freq_180deg - log_f1) / log_f_diff;

                result.gainMarginDb = -result.ampAt180deg;
                found_180deg_crossing = true;
            }
        }
    }

    // Fallbetrachtung: Wenn kein Phasendurchtritt bei -180° gefunden wird, ist der Amplitudenrand per Definition unendlich.
    if (!found_180deg_crossing) {
        result.gainMarginDb = std::numeric_limits<double>::infinity();
    }

    return result;
}


// Slot-Implementierung für den "Berechnen"-Button
void MainWindow::on_buttonBerechnen_clicked() {
    this->ui->labelGainMarginResult->setText("-");
    this->ui->labelPhaseMarginResult->setText("-");

    // 1. Benutzereingaben auslesen
    QString numStr = this->ui->lineEditNumerator->text().trimmed();
    QString denStr = this->ui->lineEditDenominator->text().trimmed();
    QString startFreqStr = this->ui->lineEditEingVon->text();
    QString endFreqStr = this->ui->lineEditEingBis->text();

    // Ersetzt Kommas in den Frequenzeingaben durch Punkte, um beide Eingabeformen zu ermöglichen.
    startFreqStr.replace(',', '.');
    endFreqStr.replace(',', '.');

    // 2. Frequenzbereich validieren
    bool ok1, ok2;
    double startFreq = startFreqStr.toDouble(&ok1);
    double endFreq = endFreqStr.toDouble(&ok2);

    if (!ok1 || !ok2 || startFreq <= 0 || endFreq <= startFreq) {
        this->ui->labelStatus->setText("Ungültiger Frequenzbereich! Start > 0 und Ende > Start erforderlich.");
        this->ui->plotAmplitude->clearGraphs();
        this->ui->plotPhase->clearGraphs();
        this->ui->plotAmplitude->replot();
        this->ui->plotPhase->replot();
        this->ui->labelNumeratorPreview->setText("");
        this->ui->labelDenominatorPreview->setText("");
        this->ui->labelGainMarginResult->setText("-");
        this->ui->labelPhaseMarginResult->setText("-");
        return;
    }

    // 3. Koeffizienten parsen und validieren
    QVector<double> numerator, denominator;
    bool isUnstable = false; // Flag für die Stabilitäts-Vorab-Prüfung

    try {
        if (numStr.isEmpty()) throw std::invalid_argument("Zähler ist leer.");
        if (denStr.isEmpty()) throw std::invalid_argument("Nenner ist leer.");

        numerator = this->parseCoefficients(numStr);
        denominator = this->parseCoefficients(denStr);

        if (numerator.isEmpty()) throw std::invalid_argument("Keine gültigen Zählerkoeffizienten gefunden.");
        if (denominator.isEmpty()) throw std::invalid_argument("Keine gültigen Nennerkoeffizienten gefunden.");

        this->ui->labelNumeratorPreview->setText(this->formatPolynomial(numerator));
        this->ui->labelDenominatorPreview->setText(this->formatPolynomial(denominator));

        // Notwendige Stabilitätsbedingung (Hurwitz): Alle Koeffizienten des Nennerpolynoms müssen positiv sein.
        for (int i = 0; i < denominator.size(); ++i) {
            if (denominator[i] <= 0) {
                isUnstable = true;
                break;
            }
        }

    } catch (const std::invalid_argument& e) {
        this->ui->labelStatus->setText(QString("Fehler bei Koeffizienten-Eingabe: %1").arg(e.what()));
        this->ui->plotAmplitude->clearGraphs();
        this->ui->plotPhase->clearGraphs();
        this->ui->plotAmplitude->replot();
        this->ui->plotPhase->replot();
        this->ui->labelNumeratorPreview->setText("");
        this->ui->labelDenominatorPreview->setText("");
        this->ui->labelGainMarginResult->setText("-");
        this->ui->labelPhaseMarginResult->setText("-");
        return;
    }

    // 4. Frequenzgang berechnen
    QVector<double> freq;
    QVector<double> amplitude;
    QVector<double> phase;
    freq.resize(NUM_POINTS);
    amplitude.resize(NUM_POINTS);
    phase.resize(NUM_POINTS);
    double lastPhase = 0;

    try {
        double LOG_F_START = log10(startFreq);
        double LOG_F_END = log10(endFreq);
        double LOG_STEP = (NUM_POINTS > 1) ? (LOG_F_END - LOG_F_START) / (NUM_POINTS - 1) : 0;

        for (int i = 0; i < freq.size(); ++i) {
            freq[i] = pow(10, LOG_F_START + i * LOG_STEP);
            double w = 2.0 * M_PI * freq[i]; // Umrechnung der Frequenz von Hz in rad/s (Kreisfrequenz)
            std::complex<double> s(0.0, w);

            // Auswertung des Zähler- und Nennerpolynoms an der Stelle s = j*w
            std::complex<double> num_val(0.0, 0.0);
            std::complex<double> den_val(0.0, 0.0);

            int num_degree = numerator.size() - 1;
            for (int j = 0; j <= num_degree; ++j) {
                num_val += numerator[j] * std::pow(s, num_degree - j);
            }

            int den_degree = denominator.size() - 1;
            for (int j = 0; j <= den_degree; ++j) {
                den_val += denominator[j] * std::pow(s, den_degree - j);
            }

            if (std::abs(den_val) < 1e-12) { // Polstelle auf der imaginären Achse
                amplitude[i] = std::numeric_limits<double>::quiet_NaN();
                phase[i] = std::numeric_limits<double>::quiet_NaN();
                if (i > 0) lastPhase = phase[i-1];
                else lastPhase = 0;
                continue;
            }

            std::complex<double> G = num_val / den_val;

            // Berechnung von Amplitude und Phase
            double betrag_G = std::abs(G);
            amplitude[i] = 20.0 * log10(betrag_G);

            if (std::isinf(amplitude[i])) { // Ergebnis von log10(0) abfangen
                amplitude[i] = std::numeric_limits<double>::quiet_NaN();
            }

            double phase_rad = std::arg(G); // Phase in Radiant
            phase[i] = phase_rad * 180.0 / M_PI; // Umrechnung in Grad

            // Phase Unwrapping: Korrigiert Phasensprünge um +/- 360°, um eine stetige Darstellung zu gewährleisten.
            if (i > 0 && !qIsNaN(phase[i-1])) {
                while (phase[i] - lastPhase > 180.0) phase[i] -= 360.0;
                while (phase[i] - lastPhase < -180.0) phase[i] += 360.0;
            }
            if (!qIsNaN(phase[i])) {
                lastPhase = phase[i];
            } else if (i > 0) {
                if (!qIsNaN(phase[i-1])) lastPhase = phase[i-1];
            } else {
                lastPhase = 0;
            }
        }
    } catch (const std::exception& e) {
        this->ui->labelStatus->setText(QString("Fehler bei der Berechnung: %1").arg(e.what()));
        this->ui->plotAmplitude->clearGraphs();
        this->ui->plotPhase->clearGraphs();
        this->ui->plotAmplitude->replot();
        this->ui->plotPhase->replot();
        this->ui->labelGainMarginResult->setText("-");
        this->ui->labelPhaseMarginResult->setText("-");
        return;
    }

    // 5. Ergebnisse verarbeiten und anzeigen
    if (isUnstable) {
        this->ui->labelGainMarginResult->setText("n. anwendbar");
        this->ui->labelPhaseMarginResult->setText("n. anwendbar");
        this->ui->labelStatus->setText("Achtung: System instabil! Stabilitätsränder nicht aussagekräftig.");
    } else {
        StabilityInfo margins = this->calculateStabilityMargins(freq, amplitude, phase);
        double gainMargin = margins.gainMarginDb;
        double phaseMargin = margins.phaseMarginDeg;

        // Anzeige für Amplitudenrand
        if (qIsNaN(gainMargin)) {
            this->ui->labelGainMarginResult->setText("n. def.");
        } else if (std::isinf(gainMargin)) {
            this->ui->labelGainMarginResult->setText("∞ dB");
        } else {
            this->ui->labelGainMarginResult->setText(QString::number(gainMargin, 'f', 2) + " dB");
        }

        // Anzeige für Phasenrand
        if (qIsNaN(phaseMargin)) {
            this->ui->labelPhaseMarginResult->setText("n. def.");
        } else if (std::isinf(phaseMargin)) {
            this->ui->labelPhaseMarginResult->setText("∞ °");
        } else {
            this->ui->labelPhaseMarginResult->setText(QString::number(phaseMargin, 'f', 2) + " °");
        }
        this->ui->labelStatus->setText("Bode-Diagramm berechnet und dargestellt!");
    }

    // 6. Ergebnisse in den Graphen darstellen
    // Konfiguration des Amplituden-Diagramms
    this->ui->plotAmplitude->clearGraphs();
    this->ui->plotAmplitude->addGraph();
    this->ui->plotAmplitude->graph(0)->setAdaptiveSampling(false);
    this->ui->plotAmplitude->graph(0)->setData(freq, amplitude);
    this->ui->plotAmplitude->xAxis->setScaleType(QCPAxis::stLogarithmic);
    QSharedPointer<QCPAxisTickerLog> logTickerAmp(new QCPAxisTickerLog);
    this->ui->plotAmplitude->xAxis->setTicker(logTickerAmp);
    this->ui->plotAmplitude->xAxis->setLabel("Frequenz (Hz)");
    this->ui->plotAmplitude->yAxis->setLabel("Amplitude (dB)");
    this->ui->plotAmplitude->xAxis->setRange(startFreq, endFreq);
    this->ui->plotAmplitude->rescaleAxes(true); // Achsen automatisch skalieren
    this->ui->plotAmplitude->replot();

    // Konfiguration des Phasen-Diagramms
    this->ui->plotPhase->clearGraphs();
    this->ui->plotPhase->addGraph();
    this->ui->plotPhase->graph(0)->setAdaptiveSampling(false);
    this->ui->plotPhase->graph(0)->setData(freq, phase);
    this->ui->plotPhase->xAxis->setScaleType(QCPAxis::stLogarithmic);
    QSharedPointer<QCPAxisTickerLog> logTickerPhase(new QCPAxisTickerLog);
    this->ui->plotPhase->xAxis->setTicker(logTickerPhase);
    this->ui->plotPhase->xAxis->setLabel("Frequenz (Hz)");
    this->ui->plotPhase->yAxis->setLabel("Phase (°)");
    this->ui->plotPhase->xAxis->setRange(startFreq, endFreq);
    this->ui->plotPhase->rescaleAxes(true);
    this->ui->plotPhase->replot();
}

// Implementierung des Slots für den Speichern-Button
void MainWindow::on_buttonSpeichern_clicked() {
    QString dateiname = QFileDialog::getSaveFileName(this, "PDF speichern", "", "PDF-Dateien (*.pdf)");
    if (dateiname.isEmpty())
        return;

    if (!dateiname.endsWith(".pdf", Qt::CaseInsensitive))
        dateiname += ".pdf";

    QString ampPfad = dateiname;
    QString phasePfad = dateiname;
    ampPfad.insert(ampPfad.lastIndexOf(".pdf"), "_Amplitude");
    phasePfad.insert(phasePfad.lastIndexOf(".pdf"), "_Phase");

    bool success1 = this->ui->plotAmplitude->savePdf(ampPfad);
    bool success2 = this->ui->plotPhase->savePdf(phasePfad);

    if (success1 && success2) {
        QString statusMsg = QString("PDFs erfolgreich gespeichert:\n%1\n%2")
        .arg(QDir::toNativeSeparators(ampPfad),
             QDir::toNativeSeparators(phasePfad));
        this->ui->labelStatus->setText(statusMsg);
        this->ui->labelStatus->setToolTip(statusMsg);

    } else {
        QString errMsg = "Fehler beim Speichern der PDF-Dateien.";
        if (!success1) errMsg += " Amplitude konnte nicht gespeichert werden.";
        if (!success2) errMsg += " Phase konnte nicht gespeichert werden.";
        this->ui->labelStatus->setText(errMsg);
        this->ui->labelStatus->setToolTip("");
    }
}
