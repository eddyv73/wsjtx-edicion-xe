// -*- Mode: C++ -*-
// Edición XE: mapa en vivo de las estaciones decodificadas
#ifndef WSJTX_MAP_WINDOW_HPP
#define WSJTX_MAP_WINDOW_HPP

#include <QWidget>
#include <QString>

class QSettings;
class QComboBox;
class QCheckBox;
class QLabel;
class MapCanvas;

class MapWindow final
  : public QWidget
{
  Q_OBJECT

public:
  explicit MapWindow (QSettings *, QWidget * parent = nullptr);
  ~MapWindow ();

  // Cuadrícula propia: centro de la proyección
  void set_home (QString const& grid);

  // Una decodificación. grid puede venir vacía: entonces se usa la posición
  // aproximada de la entidad DXCC (cty_lat / cty_lon_east).
  void add_decode (QString const& call, QString const& grid, int snr, QString const& band,
                   bool is_cq, QString const& country, QString const& flag,
                   float cty_lat, float cty_lon_east);

  Q_SIGNAL void closed () const;

protected:
  void closeEvent (QCloseEvent *) override;

private:
  void read_settings ();
  void write_settings ();
  void update_summary ();

  QSettings * settings_;
  MapCanvas * canvas_;
  QComboBox * age_combo_;
  QCheckBox * cq_only_;
  QLabel * summary_;
};

#endif
