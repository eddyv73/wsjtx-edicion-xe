// Edición XE: mapa en vivo de las estaciones decodificadas
//
// Proyección azimutal equidistante centrada en la cuadrícula propia: las
// distancias desde el centro son reales y las direcciones son el rumbo de
// antena. Los puntos se desvanecen con el tiempo hasta desaparecer.

#include "MapWindow.hpp"

#include <cmath>
#include <QBoxLayout>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QHash>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QSettings>
#include <QTimer>
#include <QToolTip>
#include <QVector>
#include <QWheelEvent>

#include "SettingsGroup.hpp"

extern int const world_land_ring_count;
extern int const world_land_ring_sizes[];
extern float const world_land_points[];

namespace
{
  double constexpr pi = 3.14159265358979323846;
  double constexpr deg = pi / 180.;
  double constexpr earth_km = 6371.;

  // Centro de una cuadrícula Maidenhead de 4 o 6 caracteres; false si no es válida
  bool grid_to_latlon (QString g, double& lat, double& lon)
  {
    g = g.trimmed ().toUpper ();
    if (g.size () < 4) return false;
    auto c = [&] (int i) { return g[i].unicode (); };
    if (c (0) < 'A' || c (0) > 'R' || c (1) < 'A' || c (1) > 'R'
        || c (2) < '0' || c (2) > '9' || c (3) < '0' || c (3) > '9') return false;
    lon = (c (0) - 'A') * 20. - 180. + (c (2) - '0') * 2.;
    lat = (c (1) - 'A') * 10. - 90. + (c (3) - '0');
    if (g.size () >= 6 && c (4) >= 'A' && c (4) <= 'X' && c (5) >= 'A' && c (5) <= 'X')
      {
        lon += (c (4) - 'A') * (5. / 60.) + 2.5 / 60.;
        lat += (c (5) - 'A') * (2.5 / 60.) + 1.25 / 60.;
      }
    else
      {
        lon += 1.;
        lat += .5;
      }
    return true;
  }

  QColor band_color (QString const& band)
  {
    static QHash<QString, QColor> const colors {
      {"160m", QColor {"#a970ff"}}, {"80m", QColor {"#7c5cff"}}, {"60m", QColor {"#5c6cff"}},
      {"40m", QColor {"#3b82f6"}}, {"30m", QColor {"#06b6d4"}}, {"20m", QColor {"#eab308"}},
      {"17m", QColor {"#84cc16"}}, {"15m", QColor {"#f97316"}}, {"12m", QColor {"#ef4444"}},
      {"10m", QColor {"#ec4899"}}, {"6m", QColor {"#a3a3a3"}}, {"2m", QColor {"#14b8a6"}},
    };
    return colors.value (band, QColor {"#e5e7eb"});
  }

  struct Station
  {
    QString call;
    QString grid;
    QString country;
    QString flag;
    QString band;
    double lat {0}, lon {0};
    double x {0}, y {0};          // proyectado, en radianes de arco
    double km {0}, az {0};
    bool approx {false};
    bool cq {false};
    int snr {-30};
    int count {0};
    QDateTime first, last;
  };
}

//
// Lienzo del mapa
//
class MapCanvas final
  : public QWidget
{
public:
  explicit MapCanvas (QWidget * parent)
    : QWidget {parent}
  {
    setMouseTracking (true);
    setMinimumSize (360, 300);
    setAttribute (Qt::WA_OpaquePaintEvent);
    set_home (19.43, -99.13);   // CDMX hasta saber la cuadrícula
  }

  void set_home (double lat, double lon)
  {
    lat0_ = lat;
    lon0_ = lon;
    land_.clear ();
    int offset = 0;
    for (int r = 0; r < world_land_ring_count; ++r)
      {
        QPolygonF poly;
        for (int i = 0; i < world_land_ring_sizes[r]; ++i, offset += 2)
          {
            double x, y;
            project (world_land_points[offset + 1], world_land_points[offset], x, y);
            poly << QPointF {x, y};
          }
        land_ << poly;
      }
    for (auto& s : stations_) place (s);
    update ();
  }

  void add (Station s)
  {
    auto now = QDateTime::currentDateTimeUtc ();
    auto it = stations_.find (s.call);
    if (it != stations_.end ())
      {
        auto& e = *it;
        ++e.count;
        e.last = now;
        e.snr = s.snr;
        e.band = s.band;
        e.cq = s.cq || e.cq;
        if (!s.approx && (e.approx || s.grid.size () > e.grid.size ()))
          {
            e.grid = s.grid; e.lat = s.lat; e.lon = s.lon; e.approx = false;
            place (e);
          }
      }
    else
      {
        s.count = 1;
        s.first = s.last = now;
        place (s);
        stations_.insert (s.call, s);
      }
    animate ();
  }

  void set_max_age_minutes (int m) { max_age_s_ = m * 60; prune (); update (); }
  void set_cq_only (bool b) { cq_only_ = b; update (); }

  // Elimina las viejas y repinta; devuelve si hay animaciones en curso
  bool tick ()
  {
    prune ();
    update ();
    auto now = QDateTime::currentDateTimeUtc ();
    for (auto const& s : stations_) if (s.last.msecsTo (now) < 4000) return true;
    return false;
  }

  QList<Station const *> visible () const
  {
    QList<Station const *> v;
    for (auto const& s : stations_) if (!cq_only_ || s.cq) v << &s;
    return v;
  }

private:
  void project (double lat, double lon, double& x, double& y) const
  {
    double p0 = lat0_ * deg, p = lat * deg, dl = (lon - lon0_) * deg;
    double cc = std::sin (p0) * std::sin (p) + std::cos (p0) * std::cos (p) * std::cos (dl);
    double c = std::acos (std::max (-1., std::min (1., cc)));
    double az = std::atan2 (std::sin (dl) * std::cos (p),
                            std::cos (p0) * std::sin (p) - std::sin (p0) * std::cos (p) * std::cos (dl));
    x = c * std::sin (az);
    y = -c * std::cos (az);
  }

  void place (Station& s) const
  {
    project (s.lat, s.lon, s.x, s.y);
    double c = std::hypot (s.x, s.y);
    s.km = c * earth_km;
    s.az = std::fmod (std::atan2 (s.x, -s.y) / deg + 360., 360.);
  }

  void prune ()
  {
    auto now = QDateTime::currentDateTimeUtc ();
    for (auto it = stations_.begin (); it != stations_.end ();)
      {
        if (it->last.secsTo (now) > max_age_s_)
          {
            if (&*it == hovered_) hovered_ = nullptr;
            it = stations_.erase (it);
          }
        else ++it;
      }
  }

  void animate ()
  {
    update ();
  }

  double scale () const { return std::min (width (), height ()) / 2. / pi * .94 * zoom_; }
  QPointF centre () const { return QPointF {width () / 2., height () / 2.} + pan_; }
  QPointF to_screen (double x, double y) const { return centre () + QPointF {x, y} * scale (); }

  void paintEvent (QPaintEvent *) override
  {
    QPainter p {this};
    p.setRenderHint (QPainter::Antialiasing);
    p.fillRect (rect (), QColor {"#0b0f14"});

    double const s = scale ();
    QPointF const c = centre ();

    // Océano: el disco de toda la Tierra
    p.setPen (QPen {QColor {"#253244"}, 1.2});
    p.setBrush (QColor {"#0f1c2b"});
    p.drawEllipse (c, pi * s, pi * s);

    // Tierra firme
    p.save ();
    p.translate (c);
    p.scale (s, s);
    p.setPen (QPen {QColor {"#3a4f66"}, 0.8 / s});
    p.setBrush (QColor {"#1c2733"});
    for (auto const& poly : land_) p.drawPolygon (poly);
    p.restore ();

    // Anillos de distancia
    QFont small = font ();
    small.setPointSizeF (small.pointSizeF () * .85);
    p.setFont (small);
    for (int km : {2500, 5000, 10000, 15000})
      {
        double r = km / earth_km * s;
        p.setPen (QPen {QColor {120, 150, 180, 70}, 1, Qt::DashLine});
        p.setBrush (Qt::NoBrush);
        p.drawEllipse (c, r, r);
        p.setPen (QColor {150, 175, 200, 150});
        p.drawText (c + QPointF {4, -r - 3}, QLocale {}.toString (km) + " km");
      }

    // Puntos cardinales
    p.setPen (QColor {150, 175, 200, 170});
    double edge = pi * s + 12;
    p.drawText (c + QPointF {-4, -edge + 4}, "N");
    p.drawText (c + QPointF {-4, edge + 6}, "S");
    p.drawText (c + QPointF {edge - 6, 4}, "E");
    p.drawText (c + QPointF {-edge - 2, 4}, "O");

    // Estaciones: de la más vieja a la más nueva, para que lo reciente quede encima
    auto now = QDateTime::currentDateTimeUtc ();
    auto list = visible ();
    std::sort (list.begin (), list.end (), [] (Station const * a, Station const * b) { return a->last < b->last; });
    int labels = 0;
    for (auto const * st : list)
      {
        double age = st->last.msecsTo (now) / 1000.;
        double fade = std::max (.18, 1. - age / std::max (60., double (max_age_s_)) * .85);
        QPointF pt = to_screen (st->x, st->y);
        QColor col = band_color (st->band);
        double r = 3. + std::max (0., std::min (1., (st->snr + 24) / 34.)) * 4.;

        if (age < 4.)          // pulso de llegada
          {
            QColor pc = col;
            pc.setAlphaF (std::max (0., .8 * (1. - age / 4.)));
            p.setPen (QPen {pc, 2});
            p.setBrush (Qt::NoBrush);
            double rr = r + age * 7.;
            p.drawEllipse (pt, rr, rr);
          }

        col.setAlphaF (fade);
        if (st->approx)
          {
            p.setPen (QPen {col, 1.4});
            p.setBrush (Qt::NoBrush);
          }
        else
          {
            QColor edgec = st->cq ? QColor {255, 255, 255} : QColor {0, 0, 0};
            edgec.setAlphaF (fade * (st->cq ? .9 : .5));
            p.setPen (QPen {edgec, st->cq ? 1.4 : .8});
            p.setBrush (col);
          }
        p.drawEllipse (pt, r, r);

        bool label = (age < 90. && (st->cq || st->km > 3000.)) || st->km >= 6000. || st == hovered_;
        if (label && labels < 80)
          {
            ++labels;
            QColor tc {235, 240, 245};
            tc.setAlphaF (std::max (.35, fade));
            p.setPen (tc);
            p.drawText (pt + QPointF {r + 3, 4}, (st->flag.size () ? st->flag + ' ' : QString {}) + st->call);
          }
      }

    // Casa
    QPointF h = c;
    QPainterPath star;
    for (int i = 0; i < 10; ++i)
      {
        double a = -pi / 2 + i * pi / 5, rr = (i % 2) ? 3.5 : 8.;
        QPointF q = h + QPointF {std::cos (a) * rr, std::sin (a) * rr};
        if (i) star.lineTo (q); else star.moveTo (q);
      }
    star.closeSubpath ();
    p.setPen (QPen {QColor {"#0b0f14"}, 1});
    p.setBrush (QColor {"#3b9eff"});
    p.drawPath (star);

    p.setPen (QColor {130, 150, 170});
    p.drawText (QPointF {8., height () - 8.},
                tr ("Rueda: zoom · Arrastrar: mover · Doble clic: centrar · Hueco = posición aproximada · Borde blanco = CQ"));
  }

  Station const * station_at (QPoint pos) const
  {
    Station const * best = nullptr;
    double bestd = 10.;
    for (auto const * st : visible ())
      {
        double d = QLineF {to_screen (st->x, st->y), QPointF {pos}}.length ();
        if (d < bestd) { bestd = d; best = st; }
      }
    return best;
  }

  void mousePressEvent (QMouseEvent * e) override
  {
    if (e->button () == Qt::LeftButton) { dragging_ = true; last_ = e->pos (); }
  }

  void mouseReleaseEvent (QMouseEvent *) override { dragging_ = false; }

  void mouseDoubleClickEvent (QMouseEvent *) override
  {
    zoom_ = 1.;
    pan_ = {};
    update ();
  }

  void mouseMoveEvent (QMouseEvent * e) override
  {
    if (dragging_)
      {
        pan_ += e->pos () - last_;
        last_ = e->pos ();
        update ();
        return;
      }
    auto st = station_at (e->pos ());
    if (st != hovered_)
      {
        hovered_ = st;
        update ();
      }
    if (st)
      {
        auto mins = st->last.secsTo (QDateTime::currentDateTimeUtc ()) / 60;
        QString when = mins < 1 ? tr ("ahora") : tr ("hace %1 min").arg (mins);
        QString pos = st->approx ? tr ("posición aproximada (país)") : st->grid;
        QToolTip::showText (e->globalPos (),
                            QString {"%1 <b>%2</b> · %3<br>%4 · %5 km · rumbo %6°<br>%7 dB · %8 · %9 vez/veces · %10"}
                            .arg (st->flag, st->call.toHtmlEscaped (), st->country.toHtmlEscaped (), pos)
                            .arg (QLocale {}.toString (qRound (st->km)))
                            .arg (qRound (st->az))
                            .arg (st->snr)
                            .arg (st->band)
                            .arg (st->count)
                            .arg (when) + (st->cq ? tr ("<br><b>Llamando CQ</b>") : QString {}),
                            this);
      }
    else
      {
        QToolTip::hideText ();
      }
  }

  void wheelEvent (QWheelEvent * e) override
  {
    double factor = std::pow (1.0015, e->angleDelta ().y ());
    double nz = std::max (.8, std::min (25., zoom_ * factor));
    QPointF pos = e->position ();
    QPointF world = (pos - centre ()) / scale ();
    zoom_ = nz;
    QPointF newc = pos - world * scale ();
    pan_ = newc - QPointF {width () / 2., height () / 2.};
    update ();
  }

  double lat0_ {0}, lon0_ {0};
  double zoom_ {1.};
  QPointF pan_;
  bool dragging_ {false};
  QPoint last_;
  int max_age_s_ {30 * 60};
  bool cq_only_ {false};
  QVector<QPolygonF> land_;
  QHash<QString, Station> stations_;
  Station const * hovered_ {nullptr};

  friend class MapWindow;
};

//
// Ventana
//
MapWindow::MapWindow (QSettings * settings, QWidget * parent)
  : QWidget {parent, Qt::Window}
  , settings_ {settings}
  , canvas_ {new MapCanvas {this}}
  , age_combo_ {new QComboBox {this}}
  , cq_only_ {new QCheckBox {tr ("Solo los que llaman CQ"), this}}
  , summary_ {new QLabel {this}}
{
  setWindowTitle (tr ("Mapa en vivo"));
  age_combo_->addItem (tr ("Últimos 15 min"), 15);
  age_combo_->addItem (tr ("Últimos 30 min"), 30);
  age_combo_->addItem (tr ("Última hora"), 60);
  age_combo_->addItem (tr ("Últimas 2 horas"), 120);
  age_combo_->addItem (tr ("Últimas 6 horas"), 360);
  summary_->setTextFormat (Qt::PlainText);

  auto top = new QHBoxLayout;
  top->addWidget (summary_, 1);
  top->addWidget (cq_only_);
  top->addWidget (age_combo_);
  auto layout = new QVBoxLayout {this};
  layout->setContentsMargins (6, 6, 6, 6);
  layout->addLayout (top);
  layout->addWidget (canvas_, 1);

  connect (age_combo_, static_cast<void (QComboBox::*) (int)> (&QComboBox::currentIndexChanged), [this] (int) {
      canvas_->set_max_age_minutes (age_combo_->currentData ().toInt ());
      update_summary ();
    });
  connect (cq_only_, &QCheckBox::toggled, [this] (bool b) {
      canvas_->set_cq_only (b);
      update_summary ();
    });

  auto timer = new QTimer {this};
  connect (timer, &QTimer::timeout, [this, timer] {
      bool busy = canvas_->tick ();
      timer->setInterval (busy ? 60 : 2000);
      update_summary ();
    });
  timer->start (2000);

  read_settings ();
  update_summary ();
}

MapWindow::~MapWindow ()
{
  write_settings ();
}

void MapWindow::closeEvent (QCloseEvent * e)
{
  write_settings ();
  hide ();
  e->ignore ();
  Q_EMIT closed ();
}

void MapWindow::read_settings ()
{
  SettingsGroup g {settings_, "LiveMap"};
  restoreGeometry (settings_->value ("geometry").toByteArray ());
  if (!settings_->contains ("geometry")) resize (900, 760);
  age_combo_->setCurrentIndex (settings_->value ("age_index", 1).toInt ());
  canvas_->set_max_age_minutes (age_combo_->currentData ().toInt ());
  cq_only_->setChecked (settings_->value ("cq_only", false).toBool ());
}

void MapWindow::write_settings ()
{
  SettingsGroup g {settings_, "LiveMap"};
  settings_->setValue ("geometry", saveGeometry ());
  settings_->setValue ("age_index", age_combo_->currentIndex ());
  settings_->setValue ("cq_only", cq_only_->isChecked ());
}

void MapWindow::set_home (QString const& grid)
{
  double lat, lon;
  if (grid_to_latlon (grid, lat, lon)) canvas_->set_home (lat, lon);
}

void MapWindow::add_decode (QString const& call, QString const& grid, int snr, QString const& band,
                            bool is_cq, QString const& country, QString const& flag,
                            float cty_lat, float cty_lon_east)
{
  Station s;
  s.call = call;
  s.country = country;
  s.flag = flag;
  s.band = band;
  s.snr = snr;
  s.cq = is_cq;
  if (grid_to_latlon (grid, s.lat, s.lon))
    {
      s.grid = grid.toUpper ();
    }
  else if (!std::isnan (cty_lat) && !std::isnan (cty_lon_east))
    {
      s.lat = cty_lat;
      s.lon = cty_lon_east;
      s.approx = true;
    }
  else
    {
      return;
    }
  canvas_->add (s);
  update_summary ();
}

void MapWindow::update_summary ()
{
  auto list = canvas_->visible ();
  QSet<QString> countries;
  Station const * far = nullptr;
  for (auto const * s : list)
    {
      if (s->country.size ()) countries << s->country;
      if (!s->approx && (!far || s->km > far->km)) far = s;
    }
  QString text = tr ("%1 estaciones · %2 países").arg (list.size ()).arg (countries.size ());
  if (far)
    {
      text += tr (" · más lejana: %1 %2 (%3 km)")
        .arg (far->flag, far->call, QLocale {}.toString (qRound (far->km)));
    }
  summary_->setText (text);
}

#include "moc_MapWindow.cpp"
