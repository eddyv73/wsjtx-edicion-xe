// Skywave FT8: tabla de decodificaciones (Actividad de la banda) con columnas reales
#ifndef XE_DECODE_TABLE_HPP__
#define XE_DECODE_TABLE_HPP__

#include <functional>
#include <QFrame>
#include <QSet>
#include <QString>

class QTableWidget;
class QLabel;

class XeDecodeTable final
  : public QFrame
{
  Q_OBJECT

public:
  explicit XeDecodeTable (QWidget * parent = nullptr);

  void set_home (QString const& grid);
  void set_my_call (QString const& call);
  // Devuelve true si el país ya se había oído antes (para marcar "País nuevo")
  void set_known_country (std::function<bool (QString const&)>);

  // Mismos datos que DisplayText::station_decoded
  void add_decode (QString const& call, QString const& grid, int snr, QString const& band,
                   bool is_cq, QString const& country, QString const& flag,
                   float cty_lat, float cty_lon_east,
                   QString const& to_call, QString const& raw_line);
  void clear_rows ();

  // Doble clic en una fila: contestarle (igual que el doble clic de WSJT-X)
  Q_SIGNAL void reply_requested (QString const& raw_line) const;

protected:
  bool eventFilter (QObject *, QEvent *) override;

private:
  // Reparte el ancho: Mensaje toma lo que sobra; si se arrastra el borde Mensaje|País, País compensa
  void fit_columns (int changed = -1);
  void add_separator (QString const& text);
  void trim ();

  QTableWidget * table_;
  QLabel * count_;
  QString my_call_;
  double home_lat_ {0}, home_lon_ {0};
  bool have_home_ {false};
  std::function<bool (QString const&)> known_country_;
  QSet<QString> new_this_session_;
  QString last_period_;
  QString last_sep_;
  int period_count_ {0};
  bool fitting_ {false};
};

#endif
