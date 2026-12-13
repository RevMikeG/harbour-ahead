#ifndef TRANSITBOARDCONTROLLER_H
#define TRANSITBOARDCONTROLLER_H
#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include "TransitousClient.h"

class TransitBoardController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchChanged)
    Q_PROPERTY(bool searchBusy READ searchBusy NOTIFY searchChanged)
    Q_PROPERTY(QString searchError READ searchError NOTIFY searchChanged)
    Q_PROPERTY(QVariantList stops READ stops NOTIFY stopsChanged)
    Q_PROPERTY(QVariantMap selectedStop READ selectedStop NOTIFY boardChanged)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY boardChanged)
    Q_PROPERTY(bool arrivals READ arrivals NOTIFY boardChanged)
    Q_PROPERTY(bool stopsBusy READ stopsBusy NOTIFY stopsChanged)
    Q_PROPERTY(bool boardBusy READ boardBusy NOTIFY boardChanged)
    Q_PROPERTY(QString stopsError READ stopsError NOTIFY stopsChanged)
    Q_PROPERTY(QString boardError READ boardError NOTIFY boardChanged)
    Q_PROPERTY(QString updatedText READ updatedText NOTIFY boardChanged)
public:
    explicit TransitBoardController(QObject *parent = nullptr);
    QVariantList searchResults() const { return m_searchResults; }
    bool searchBusy() const { return m_searchBusy; }
    QString searchError() const { return m_searchError; }
    Q_INVOKABLE void searchStops(const QString &text);
    QVariantList stops() const { return m_stops; }
    QVariantMap selectedStop() const { return m_stop; }
    QVariantList rows() const { return m_rows; }
    bool arrivals() const { return m_arrivals; }
    bool stopsBusy() const { return m_stopsBusy; }
    bool boardBusy() const { return m_boardBusy; }
    QString stopsError() const { return m_stopsError; }
    QString boardError() const { return m_boardError; }
    QString updatedText() const { return m_updatedText; }
    Q_INVOKABLE void loadStops(double south, double west, double north, double east);
    Q_INVOKABLE void clearStops();
    Q_INVOKABLE void openBoard(const QVariantMap &stop, bool arrivals = false);
    Q_INVOKABLE void refreshBoard();
    Q_INVOKABLE void closeBoard();
signals:
    void searchChanged();
    void stopsChanged();
    void boardChanged();
private:
    TransitousClient m_searchClient;
    QVariantList m_searchResults;
    bool m_searchBusy = false;
    QString m_searchError;
    TransitousClient m_mapClient;
    TransitousClient m_boardClient;
    QVariantList m_stops, m_rows;
    QVariantMap m_stop;
    QString m_stopsError, m_boardError, m_updatedText;
    bool m_arrivals = false, m_stopsBusy = false, m_boardBusy = false;
    quint64 m_stopGeneration = 0, m_boardGeneration = 0;
};
#endif
