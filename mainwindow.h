#ifndef MAINWINDOW_H // Verhindert doppeltes Einbinden der Header-Datei
#define MAINWINDOW_H

#include <QMainWindow> // Basisklasse für Hauptfenster in Qt
#include <QVector>     // Für die Verwendung von dynamischen Arrays (QVector)
#include <QString>     // Für die Arbeit mit Texten (Strings)
#include <QPair>       // Wird für den Rückgabetyp von calculateStabilityMargins benötigt, wenn man zwei double zurückgeben will
#include <limits>      // Für std::numeric_limits, z.B. für NaN in StabilityInfo

// Eigene Struktur, um alle Infos zu den Stabilitätsrändern zusammenzufassen.
// Fand ich übersichtlicher, als viele einzelne Werte zurückzugeben.
struct StabilityInfo {
    // Amplitudenrand in Dezibel, NaN wenn nicht definiert
    double gainMarginDb = std::numeric_limits<double>::quiet_NaN();
    // Phasenrand in Grad, NaN wenn nicht definiert
    double phaseMarginDeg = std::numeric_limits<double>::quiet_NaN();
    // Frequenz, bei der die Amplitude 0dB ist (für Phasenrand)
    double freq0dB = std::numeric_limits<double>::quiet_NaN();
    // Tatsächliche Phase (interpoliert) bei der freq0dB
    double phaseAt0dB = std::numeric_limits<double>::quiet_NaN();
    // Frequenz, bei der die Phase -180 Grad ist (für Amplitudenrand)
    double freq180deg = std::numeric_limits<double>::quiet_NaN();
    // Tatsächliche Amplitude (interpoliert, in dB) bei der freq180deg
    double ampAt180deg = std::numeric_limits<double>::quiet_NaN();
};

// Standard Qt-Namespace für UI-Elemente
QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow; // Forward-Deklaration der vom Designer generierten UI-Klasse
}
QT_END_NAMESPACE

// Hauptklasse für unser Anwendungsfenster, erbt von QMainWindow
class MainWindow : public QMainWindow
{
    Q_OBJECT // Makro, notwendig für Qt's Signal-Slot-Mechanismus und Meta-Objekt-System

public:
    // Konstruktor des Hauptfensters, 'parent = nullptr' ist Standard für Top-Level-Widgets
    MainWindow(QWidget *parent = nullptr);
    // Destruktor, wird aufgerufen, wenn das Fenster geschlossen/zerstört wird
    ~MainWindow();

    // Slots sind spezielle Funktionen, die auf Signale reagieren können (z.B. Button-Klicks)
private slots:
    // Slot, der aufgerufen wird, wenn der "Berechnen"-Button geklickt wird
    void on_buttonBerechnen_clicked();
    // Slot für den "Speichern"-Button
    void on_buttonSpeichern_clicked();
    // Slot für den Info-Button (auskommentiert, da wir jetzt Tooltips verwenden)
    // void on_buttonInfo_clicked();

    // Private Mitglieder der Klasse (Variablen und Hilfsfunktionen)
private:
    // Zeiger auf das Objekt, das die vom Qt Designer erstellten UI-Elemente enthält
    Ui::MainWindow *ui;

    // Eigene Hilfsfunktion, um die Koeffizienten-Strings (z.B. "1 2 3")
    // in einen Vektor von double-Zahlen umzuwandeln.
    QVector<double> parseCoefficients(const QString& input);

    // Eigene Hilfsfunktion, um einen Vektor von Koeffizienten wieder
    // als lesbares Polynom (z.B. "1s^2 + 2s + 3") darzustellen.
    QString formatPolynomial(const QVector<double>& coeffs);

    // Eigene Hilfsfunktion zur Berechnung der Stabilitätsränder.
    // Gibt eine Struktur mit allen relevanten Informationen zurück.
    StabilityInfo calculateStabilityMargins(
        const QVector<double>& freq,            // Vektor der Frequenzen
        const QVector<double>& amplitude_dB,    // Vektor der Amplitudenwerte in dB
        const QVector<double>& phase_original_deg); // Vektor der *originalen* Phasenwerte in Grad
};
#endif // MAINWINDOW_H
