// -*- Mode: C++ -*-
// Skywave FT8: mapa en vivo de las estaciones decodificadas
//
//  - mapa azimutal centrado en la cuadrícula propia, con la línea gris (día/noche)
//  - "¿A quién le contesto?": los que llaman CQ con más probabilidad de contestar
//  - "¿Quién me oye?": reportes de PSK Reporter de la propia señal (solo lectura)
//  - aviso de país nuevo (y de cuando alguien le contesta a uno)
//  - medidor de banda abierta
#ifndef WSJTX_MAP_WINDOW_HPP
#define WSJTX_MAP_WINDOW_HPP

#include <functional>
#include <QWidget>
#include <QSet>
#include <QHash>
#include <QDateTime>
#include <QString>

class QSettings;
class QComboBox;
class QCheckBox;
class QLabel;
class QPushButton;
class QSplitter;
class QTreeWidget;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class MapCanvas;
class BandMeter;

class MapWindow final
  : public QWidget
{
  Q_OBJECT

public:
  explicit MapWindow (QSettings *, QWidget * parent = nullptr);
  ~MapWindow ();

  // Cuadrícula propia: centro de la proyección
  void set_home (QString const& grid);
  // Indicativo propio: para "¿quién me oye?" y para avisar cuando alguien nos contesta
  void set_my_call (QString const& call);
  // Para saber el país de un indicativo (lo usa el historial de países oídos)
  void set_country_lookup (std::function<QString (QString const&)>);
  // Banda en la que está el radio ahora
  void set_band_source (std::function<QString ()>);

  // Una decodificación. grid puede venir vacía: entonces se usa la posición
  // aproximada de la entidad DXCC (cty_lat / cty_lon_east). to_call es la
  // primera palabra del mensaje (a quién se dirige, o "CQ") y raw_line la línea
  // tal como la dio el decodificador (sirve para contestarle).
  void add_decode (QString const& call, QString const& grid, int snr, QString const& band,
                   bool is_cq, QString const& country, QString const& flag,
                   float cty_lat, float cty_lon_east,
                   QString const& to_call, QString const& raw_line);

  // ¿Ya se había oído este país antes? (lo usa la tabla de decodificaciones)
  bool is_known_country (QString const& country);

  // Pide a WSJT-X contestarle a esta decodificación (igual que el doble clic)
  Q_SIGNAL void reply_requested (QString const& raw_line) const;
  Q_SIGNAL void closed () const;

protected:
  void closeEvent (QCloseEvent *) override;

private:
  void read_settings ();
  void write_settings ();
  void update_summary ();
  void update_candidates ();
  void reply_to_selected ();
  void query_psk_reporter ();
  void psk_reply_finished (QNetworkReply *);
  void load_known_countries ();
  void remember_country (QString const& country);
  void check_new_country (QString const& call, QString const& country, QString const& flag,
                          bool has_grid, QString const& band);
  void show_toast (QString const& text, bool important = false);
  void notify (QString const& title, QString const& text, QString const& sound);

  QSettings * settings_;
  MapCanvas * canvas_;
  BandMeter * meter_;
  QComboBox * age_combo_;
  QComboBox * projection_;   // Skywave FT8: tipo de mapa
  QCheckBox * cq_only_;
  QCheckBox * heard_by_;
  QCheckBox * alerts_;
  QLabel * summary_;
  QLabel * toast_;
  QTimer * toast_timer_;
  QSplitter * splitter_;
  QTreeWidget * candidates_;
  QPushButton * reply_button_;
  QWidget * side_ {nullptr};
  QLabel * no_cq_ {nullptr};
  QLabel * psk_status_;
  QNetworkAccessManager * network_;
  QTimer * psk_timer_;

  QString my_call_;
  std::function<QString (QString const&)> country_of_;
  std::function<QString ()> band_of_;
  QSet<QString> known_countries_;
  bool known_loaded_ {false};
  bool toast_important_ {false};
  QHash<QString, QDateTime> replied_alerts_;
  QDateTime last_psk_query_;
};

#endif
