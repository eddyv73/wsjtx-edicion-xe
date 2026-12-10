// Edición XE: mapa en vivo de las estaciones decodificadas
//
// Proyección azimutal equidistante centrada en la cuadrícula propia: las
// distancias desde el centro son reales y las direcciones son el rumbo de
// antena. Los puntos se desvanecen con el tiempo hasta desaparecer.
//
// Además: la línea gris (día/noche), el panel "¿A quién le contesto?", los
// reportes de PSK Reporter de la propia señal, el aviso de país nuevo y un
// medidor de qué tan abierta está cada banda.

#include "MapWindow.hpp"

#include <algorithm>
#include <cmath>
#include <QBoxLayout>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSplitter>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>
#include <QUrl>
#include <QUrlQuery>
#include <QVector>
#include <QWheelEvent>
#include <QXmlStreamReader>

#include "SettingsGroup.hpp"
#include "Radio.hpp"
#include "Decoder/decodedtext.h"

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
    if (g.left (4) == "RR73") return false;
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

  QString band_for_hz (double hz)
  {
    struct B { double lo, hi; char const * name; };
    static B const bands[] {
      {1.8e6, 2.0e6, "160m"}, {3.5e6, 4.0e6, "80m"}, {5.3e6, 5.5e6, "60m"}, {7.0e6, 7.3e6, "40m"},
      {10.1e6, 10.15e6, "30m"}, {14.0e6, 14.35e6, "20m"}, {18.068e6, 18.168e6, "17m"},
      {21.0e6, 21.45e6, "15m"}, {24.89e6, 24.99e6, "12m"}, {28.0e6, 29.7e6, "10m"},
      {50.0e6, 54.0e6, "6m"}, {144.0e6, 148.0e6, "2m"},
    };
    for (auto const& b : bands) if (hz >= b.lo && hz <= b.hi) return b.name;
    return {};
  }

  // Punto donde el Sol está en el cénit (grados; longitud positiva al este)
  void subsolar_point (QDateTime const& utc, double& lat, double& lon)
  {
    double n = utc.toMSecsSinceEpoch () / 86400000. + 2440587.5 - 2451545.;
    double L = std::fmod (280.460 + 0.9856474 * n, 360.);
    double g = std::fmod (357.528 + 0.9856003 * n, 360.) * deg;
    double lambda = (L + 1.915 * std::sin (g) + 0.020 * std::sin (2 * g)) * deg;
    double eps = (23.439 - 0.0000004 * n) * deg;
    double ra = std::atan2 (std::cos (eps) * std::sin (lambda), std::cos (lambda)) / deg;
    double dec = std::asin (std::sin (eps) * std::sin (lambda)) / deg;
    double gmst = std::fmod (18.697374558 + 24.06570982441908 * n, 24.);
    lat = dec;
    lon = std::fmod (ra - gmst * 15. + 540., 360.) - 180.;
  }

  QRegularExpression const callsign_re {R"(^(?=.*\d)(?=.*[A-Z])[A-Z0-9/]{3,12}$)"};

  // Quién manda el mensaje: después de "CQ [modificador]" o la segunda palabra
  QString sender_of (QStringList const& w)
  {
    if (w.isEmpty ()) return {};
    if (w[0] == "CQ" || w[0] == "QRZ")
      {
        for (int i = 1; i < w.size () && i < 3; ++i)
          if (callsign_re.match (w[i]).hasMatch ()) return w[i];
        return {};
      }
    return w.size () > 1 ? w[1] : QString {};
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
    bool cq {false};              // ha llamado CQ alguna vez
    bool calling {false};         // su último mensaje fue un CQ
    bool new_country {false};     // fue la primera vez que oímos su país
    int snr {-30};
    int count {0};
    int cq_count {0};
    QString cq_raw;               // línea de su último CQ (para contestarle)
    QString cq_mod;               // "DX", "NA", "POTA"...
    QDateTime first, last, last_cq, addressed;
  };

  struct Hearer                   // estación que reportó nuestra señal (PSK Reporter)
  {
    QString call;
    QString grid;
    QString band;
    int snr {-30};
    double x {0}, y {0}, km {0};
    QDateTime when;
  };

  struct Candidate
  {
    Station const * st;
    double score;
    QStringList why;
    bool star;
    bool busy;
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
    for (auto& h : hearers_) place_hearer (h);
    night_time_ = {};
    update ();
  }

  // Devuelve la estación guardada
  Station& add (Station s, bool is_cq, QString const& raw, QString const& cq_mod)
  {
    auto now = QDateTime::currentDateTimeUtc ();
    auto it = stations_.find (s.call);
    if (it == stations_.end ())
      {
        s.count = 0;
        s.first = now;
        place (s);
        it = stations_.insert (s.call, s);
      }
    auto& e = *it;
    ++e.count;
    e.last = now;
    e.snr = s.snr;
    e.band = s.band;
    e.calling = is_cq;
    if (is_cq)
      {
        e.cq = true;
        ++e.cq_count;
        e.last_cq = now;
        e.cq_raw = raw;
        e.cq_mod = cq_mod;
      }
    if (!s.approx && (e.approx || s.grid.size () > e.grid.size ()))
      {
        e.grid = s.grid; e.lat = s.lat; e.lon = s.lon; e.approx = false;
        place (e);
      }
    update ();
    return e;
  }

  // Alguien le mandó un mensaje a esta estación (ya está en QSO)
  void mark_addressed (QString const& call)
  {
    auto it = stations_.find (call);
    if (it != stations_.end ()) it->addressed = QDateTime::currentDateTimeUtc ();
  }

  void mark_new_country (QString const& call)
  {
    auto it = stations_.find (call);
    if (it != stations_.end ()) it->new_country = true;
  }

  Station const * station (QString const& call) const
  {
    auto it = stations_.find (call);
    return it == stations_.end () ? nullptr : &*it;
  }

  void set_hearers (QVector<Hearer> h)
  {
    hearers_ = std::move (h);
    for (auto& e : hearers_) place_hearer (e);
    update ();
  }

  void set_show_hearers (bool b) { show_hearers_ = b; update (); }
  void set_max_age_minutes (int m) { max_age_s_ = m * 60; prune (); update (); }
  void set_cq_only (bool b) { cq_only_ = b; update (); }
  void set_highlight (QString const& call) { highlight_ = call; update (); }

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

  QList<Hearer const *> visible_hearers () const
  {
    QList<Hearer const *> v;
    if (!show_hearers_) return v;
    auto now = QDateTime::currentDateTimeUtc ();
    for (auto const& h : hearers_) if (h.when.secsTo (now) <= max_age_s_) v << &h;
    return v;
  }

  // Los que están llamando CQ ahorita, ordenados por probabilidad de contestarnos
  QVector<Candidate> candidates (QString const& band) const
  {
    QVector<Candidate> out;
    auto now = QDateTime::currentDateTimeUtc ();
    static QSet<QString> const away {"DX", "EU", "AS", "AF", "OC", "SA", "JA", "VK", "ZL", "ASIA"};
    for (auto const& s : stations_)
      {
        if (!s.calling || !s.last_cq.isValid () || s.last_cq.secsTo (now) > 50 || s.cq_raw.isEmpty ()) continue;
        if (band.size () && s.band != band) continue;
        bool busy = s.addressed.isValid () && s.addressed.secsTo (now) < 45;
        bool directed = away.contains (s.cq_mod);
        double score = std::max (-24, std::min (10, s.snr))
          + std::min (s.cq_count, 6)
          + (busy ? -8. : 4.)
          + s.km / 2500.
          + (directed ? -6. : 0.)
          + (s.new_country ? 5. : 0.);
        QStringList why;
        if (s.snr >= -10) why << QObject::tr ("señal fuerte");
        else if (s.snr <= -18) why << QObject::tr ("débil");
        if (busy) why << QObject::tr ("ya le contestan");
        else if (s.cq_count >= 3) why << QObject::tr ("nadie le contesta");
        if (s.new_country) why << QObject::tr ("¡país nuevo!");
        if (directed) why << QObject::tr ("pide CQ %1").arg (s.cq_mod);
        else if (s.cq_mod.size ()) why << QObject::tr ("CQ %1").arg (s.cq_mod);
        if (s.km >= 5000.) why << QObject::tr ("lejos");
        out << Candidate {&s, score, why, s.snr >= -12 && !busy && !directed, busy};
      }
    std::sort (out.begin (), out.end (), [] (Candidate const& a, Candidate const& b) { return a.score > b.score; });
    if (out.size () > 12) out.resize (12);
    return out;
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

  // Inversa: de coordenadas del mapa a latitud/longitud
  void unproject (double x, double y, double& lat, double& lon) const
  {
    double c = std::hypot (x, y);
    double az = std::atan2 (x, -y);
    double p0 = lat0_ * deg;
    double sl = std::sin (p0) * std::cos (c) + std::cos (p0) * std::sin (c) * std::cos (az);
    double p = std::asin (std::max (-1., std::min (1., sl)));
    lat = p / deg;
    lon = lon0_ + std::atan2 (std::sin (az) * std::sin (c) * std::cos (p0),
                              std::cos (c) - std::sin (p0) * sl) / deg;
  }

  void place (Station& s) const
  {
    project (s.lat, s.lon, s.x, s.y);
    double c = std::hypot (s.x, s.y);
    s.km = c * earth_km;
    s.az = std::fmod (std::atan2 (s.x, -s.y) / deg + 360., 360.);
  }

  void place_hearer (Hearer& h) const
  {
    double lat, lon;
    if (!grid_to_latlon (h.grid, lat, lon)) { h.km = -1; return; }
    project (lat, lon, h.x, h.y);
    h.km = std::hypot (h.x, h.y) * earth_km;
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

  // Sombra de la noche y línea gris; se recalcula cada minuto
  void update_night ()
  {
    auto now = QDateTime::currentDateTimeUtc ();
    if (night_time_.isValid () && night_time_.secsTo (now) < 60) return;
    night_time_ = now;
    double slat, slon;
    subsolar_point (now, slat, slon);
    double sd = std::sin (slat * deg), cd = std::cos (slat * deg);
    int const N = 260;
    night_ = QImage {N, N, QImage::Format_ARGB32};
    for (int j = 0; j < N; ++j)
      {
        auto line = reinterpret_cast<QRgb *> (night_.scanLine (j));
        double y = (j + .5) / N * 2 * pi - pi;
        for (int i = 0; i < N; ++i)
          {
            double x = (i + .5) / N * 2 * pi - pi;
            if (std::hypot (x, y) > pi) { line[i] = qRgba (0, 0, 0, 0); continue; }
            double lat, lon;
            unproject (x, y, lat, lon);
            double h = std::asin (std::sin (lat * deg) * sd
                                  + std::cos (lat * deg) * cd * std::cos ((lon - slon) * deg)) / deg;
            double a = h >= 0 ? 0. : std::min (1., -h / 12.) * .68;            // noche
            double gl = std::max (0., 1. - std::abs (h + 3.) / 5.) * .38;       // línea gris
            if (h > 0 && gl <= 0.)                                            // día: un poco más claro
              {
                line[i] = qRgba (150, 190, 230, int (std::min (1., h / 8.) * .10 * 255));
                continue;
              }
            double r = 4 * (1 - gl) + 255 * gl, g = 8 * (1 - gl) + 180 * gl, b = 22 * (1 - gl) + 80 * gl;
            line[i] = qRgba (int (r), int (g), int (b), int (std::max (a, gl) * 255));
          }
      }
  }

  double scale () const { return std::min (width (), height ()) / 2. / pi * .94 * zoom_; }
  QPointF centre () const { return QPointF {width () / 2., height () / 2.} + pan_; }
  QPointF to_screen (double x, double y) const { return centre () + QPointF {x, y} * scale (); }

  void paintEvent (QPaintEvent *) override
  {
    QPainter p {this};
    p.setRenderHint (QPainter::Antialiasing);
    p.setRenderHint (QPainter::SmoothPixmapTransform);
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

    // Noche y línea gris
    update_night ();
    p.drawImage (QRectF {c - QPointF {pi * s, pi * s}, QSizeF {2 * pi * s, 2 * pi * s}}, night_);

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

    struct Label { QPointF at; QString text; double prio; QColor color; };
    QVector<Label> labels;
    auto now = QDateTime::currentDateTimeUtc ();

    // Quién nos oye (PSK Reporter): triángulos cian con una línea tenue desde casa
    for (auto const * h : visible_hearers ())
      {
        if (h->km < 0) continue;
        QPointF pt = to_screen (h->x, h->y);
        p.setPen (QPen {QColor {34, 211, 238, 45}, 1});
        p.drawLine (c, pt);
        double r = 4. + std::max (0., std::min (1., (h->snr + 24) / 34.)) * 3.;
        QPolygonF tri;
        tri << pt + QPointF {0, -r} << pt + QPointF {r * .9, r * .7} << pt + QPointF {-r * .9, r * .7};
        p.setPen (QPen {QColor {"#0b0f14"}, .8});
        p.setBrush (QColor {"#22d3ee"});
        p.drawPolygon (tri);
        if (h->km > 1500.)
          labels << Label {pt + QPointF {r + 3, 4}, h->call, 200 + h->km / 100., QColor {"#67e8f9"}};
      }

    // Estaciones: de la más vieja a la más nueva, para que lo reciente quede encima
    auto list = visible ();
    std::sort (list.begin (), list.end (), [] (Station const * a, Station const * b) { return a->last < b->last; });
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
        if (st->call == highlight_)   // seleccionada en "¿A quién le contesto?"
          {
            p.setPen (QPen {QColor {"#facc15"}, 2});
            p.setBrush (Qt::NoBrush);
            p.drawEllipse (pt, r + 6, r + 6);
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

        double prio = st->km / 100. + std::max (0., 60. - age / 10.)
          + (st->calling && age < 60. ? 40. : 0.) + (st->new_country ? 80. : 0.)
          + (st == hovered_ || st->call == highlight_ ? 1000. : 0.);
        QColor tc {235, 240, 245};
        tc.setAlphaF (std::max (.35, fade));
        labels << Label {pt + QPointF {r + 3, 4}, (st->flag.size () ? st->flag + ' ' : QString {}) + st->call, prio, tc};
      }

    // Etiquetas: primero las importantes, sin encimarse
    std::sort (labels.begin (), labels.end (), [] (Label const& a, Label const& b) { return a.prio > b.prio; });
    QFontMetricsF fm {p.font ()};
    QVector<QRectF> taken;
    int drawn = 0;
    for (auto const& l : labels)
      {
        if (drawn >= 70) break;
        QRectF box = fm.boundingRect (l.text);
        QRectF right = box.translated (l.at).adjusted (-2, -1, 2, 1);
        QRectF left = right.translated (-(right.width () + 18), 0);
        QRectF chosen;
        for (auto const& cand : {right, left})
          {
            bool free = true;
            for (auto const& t : taken) if (t.intersects (cand)) { free = false; break; }
            if (free) { chosen = cand; break; }
          }
        if (chosen.isNull () && l.prio < 1000.) continue;
        if (chosen.isNull ()) chosen = right;
        taken << chosen;
        p.setPen (l.color);
        p.drawText (QPointF {chosen.left () + 2, l.at.y ()}, l.text);
        ++drawn;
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
                tr ("Rueda: zoom · Arrastrar: mover · Doble clic: centrar · Borde blanco = CQ · ▲ cian = te oyó · Sombra = noche, franja dorada = línea gris"));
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

  Hearer const * hearer_at (QPoint pos) const
  {
    Hearer const * best = nullptr;
    double bestd = 10.;
    for (auto const * h : visible_hearers ())
      {
        if (h->km < 0) continue;
        double d = QLineF {to_screen (h->x, h->y), QPointF {pos}}.length ();
        if (d < bestd) { bestd = d; best = h; }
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
    auto now = QDateTime::currentDateTimeUtc ();
    if (st)
      {
        auto mins = st->last.secsTo (now) / 60;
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
                            .arg (when) + (st->calling ? tr ("<br><b>Llamando CQ</b>") : QString {}),
                            this);
      }
    else if (auto h = hearer_at (e->pos ()))
      {
        auto mins = h->when.secsTo (now) / 60;
        QToolTip::showText (e->globalPos (),
                            tr ("▲ <b>%1</b> te escuchó<br>%2 · %3 km<br>%4 dB · %5 · hace %6 min")
                            .arg (h->call.toHtmlEscaped (), h->grid)
                            .arg (QLocale {}.toString (qRound (h->km)))
                            .arg (h->snr)
                            .arg (h->band)
                            .arg (mins),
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
  bool show_hearers_ {false};
  QString highlight_;
  QVector<QPolygonF> land_;
  QHash<QString, Station> stations_;
  QVector<Hearer> hearers_;
  Station const * hovered_ {nullptr};
  QImage night_;
  QDateTime night_time_;
};

//
// Medidor de banda abierta: una "pastilla" por banda con lo oído en los últimos 15 min
//
class BandMeter final
  : public QWidget
{
public:
  explicit BandMeter (QWidget * parent)
    : QWidget {parent}
  {
    setMinimumHeight (30);
    setSizePolicy (QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMouseTracking (true);
  }

  void add (QString const& band, QString const& call, double km)
  {
    if (band.isEmpty ()) return;
    hits_ << Hit {QDateTime::currentDateTimeUtc (), band, call, km};
  }

  void set_current (QString const& band) { current_ = band; }

  void refresh ()
  {
    auto now = QDateTime::currentDateTimeUtc ();
    while (hits_.size () && hits_.front ().t.secsTo (now) > 6 * 3600) hits_.removeFirst ();
    update ();
  }

  QSize sizeHint () const override { return {600, 30}; }

private:
  struct Hit { QDateTime t; QString band; QString call; double km; };
  struct State { QString band; int n; double far; int mins_ago; QString text; QColor color; };

  QVector<State> states () const
  {
    static QStringList const order {"160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "2m"};
    auto now = QDateTime::currentDateTimeUtc ();
    QVector<State> out;
    for (auto const& b : order)
      {
        QSet<QString> recent;
        double far = 0;
        QDateTime newest;
        for (auto const& h : hits_)
          {
            if (h.band != b) continue;
            if (!newest.isValid () || h.t > newest) newest = h.t;
            if (h.t.secsTo (now) <= 15 * 60) { recent << h.call; far = std::max (far, h.km); }
          }
        bool listening = b == current_;
        if (!newest.isValid () && !listening) continue;
        State s {b, recent.size (), far, newest.isValid () ? int (newest.secsTo (now) / 60) : -1, {}, {}};
        if (!listening && recent.isEmpty ())
          {
            s.color = QColor {"#4b5563"};
            s.text = tr ("%1 · oída hace %2").arg (b, s.mins_ago >= 60 ? tr ("%1 h").arg (s.mins_ago / 60) : tr ("%1 min").arg (s.mins_ago));
          }
        else
          {
            QString state;
            if (s.n >= 12 || far >= 7000.) { state = tr ("abierta"); s.color = QColor {"#22c55e"}; }
            else if (s.n >= 4 || far >= 3000.) { state = tr ("regular"); s.color = QColor {"#eab308"}; }
            else if (s.n >= 1) { state = tr ("floja"); s.color = QColor {"#ef4444"}; }
            else { state = tr ("cerrada"); s.color = QColor {"#6b7280"}; }
            s.text = s.n
              ? tr ("%1 %2 · %3 est · %4 km").arg (b, state).arg (s.n).arg (QLocale {}.toString (qRound (far)))
              : tr ("%1 %2").arg (b, state);
          }
        out << s;
      }
    return out;
  }

  void paintEvent (QPaintEvent *) override
  {
    QPainter p {this};
    p.setRenderHint (QPainter::Antialiasing);
    p.fillRect (rect (), QColor {"#0b0f14"});
    QFont f = font ();
    f.setPointSizeF (f.pointSizeF () * .9);
    p.setFont (f);
    QFontMetricsF fm {f};
    double x = 6;
    p.setPen (QColor {130, 150, 170});
    QString head = tr ("Bandas (15 min):");
    p.drawText (QPointF {x, height () / 2. + fm.ascent () / 2.5}, head);
    x += fm.horizontalAdvance (head) + 10;
    for (auto const& s : states ())
      {
        double w = fm.horizontalAdvance (s.text) + 26;
        QRectF r {x, 4, w, height () - 8.};
        bool cur = s.band == current_;
        p.setPen (QPen {cur ? QColor {"#3b9eff"} : QColor {"#253244"}, cur ? 1.6 : 1});
        p.setBrush (QColor {"#141b24"});
        p.drawRoundedRect (r, r.height () / 2, r.height () / 2);
        p.setPen (Qt::NoPen);
        p.setBrush (s.color);
        p.drawEllipse (QPointF {r.left () + 11, r.center ().y ()}, 4.5, 4.5);
        p.setPen (QColor {225, 232, 240});
        p.drawText (QPointF {r.left () + 20, r.center ().y () + fm.ascent () / 2.5}, s.text);
        x += w + 6;
      }
  }

  void mouseMoveEvent (QMouseEvent * e) override
  {
    QToolTip::showText (e->globalPos (),
                        tr ("Estaciones distintas oídas en cada banda en los últimos 15 minutos.<br>"
                            "<b>Abierta</b>: 12 o más, o alguna a más de 7,000 km · <b>Regular</b>: 4 o más, o a más de 3,000 km<br>"
                            "El radio solo escucha una banda a la vez: las demás muestran cuándo se oyeron por última vez."),
                        this);
  }

  QVector<Hit> hits_;
  QString current_;
};

//
// Ventana
//
MapWindow::MapWindow (QSettings * settings, QWidget * parent)
  : QWidget {parent, Qt::Window}
  , settings_ {settings}
  , canvas_ {new MapCanvas {this}}
  , meter_ {new BandMeter {this}}
  , age_combo_ {new QComboBox {this}}
  , cq_only_ {new QCheckBox {tr ("Solo CQ"), this}}
  , heard_by_ {new QCheckBox {tr ("¿Quién me oye?"), this}}
  , alerts_ {new QCheckBox {tr ("Avisar países nuevos"), this}}
  , summary_ {new QLabel {this}}
  , toast_ {new QLabel {this}}
  , toast_timer_ {new QTimer {this}}
  , splitter_ {new QSplitter {Qt::Horizontal, this}}
  , candidates_ {new QTreeWidget {this}}
  , reply_button_ {new QPushButton {tr ("Contestarle ▶"), this}}
  , psk_status_ {new QLabel {this}}
  , network_ {new QNetworkAccessManager {this}}
  , psk_timer_ {new QTimer {this}}
{
  setWindowTitle (tr ("Mapa en vivo"));
  age_combo_->addItem (tr ("Últimos 15 min"), 15);
  age_combo_->addItem (tr ("Últimos 30 min"), 30);
  age_combo_->addItem (tr ("Última hora"), 60);
  age_combo_->addItem (tr ("Últimas 2 horas"), 120);
  age_combo_->addItem (tr ("Últimas 6 horas"), 360);
  summary_->setTextFormat (Qt::PlainText);
  heard_by_->setToolTip (tr ("Muestra en el mapa (▲ cian) quién reportó tu señal en PSK Reporter.\n"
                             "Solo consulta, cada 5 minutos; no cambia nada de tu configuración."));
  alerts_->setToolTip (tr ("Notificación con sonido cuando aparece un país que nunca habías oído,\n"
                           "y cuando alguien te contesta."));

  toast_->setVisible (false);
  toast_->setWordWrap (true);
  toast_->setStyleSheet ("QLabel { background: #1d4f86; color: #ffffff; border-radius: 6px; padding: 6px 10px; font-weight: bold; }");
  toast_timer_->setSingleShot (true);
  connect (toast_timer_, &QTimer::timeout, toast_, &QLabel::hide);

  // Panel "¿A quién le contesto?"
  auto side = new QWidget {this};
  auto side_layout = new QVBoxLayout {side};
  side_layout->setContentsMargins (0, 0, 0, 0);
  auto title = new QLabel {tr ("🎯 ¿A quién le contesto?"), side};
  title->setStyleSheet ("QLabel { font-weight: bold; font-size: 14px; }");
  auto hint = new QLabel {tr ("Están llamando CQ ahorita. ⭐ = buena probabilidad: se oyen fuerte y nadie les contesta. "
                              "Doble clic (o el botón) = contestarle, igual que doble clic en WSJT-X."), side};
  hint->setWordWrap (true);
  hint->setStyleSheet ("QLabel { color: #9aa7b5; }");
  candidates_->setColumnCount (4);
  candidates_->setHeaderLabels ({tr ("Estación"), tr ("dB"), tr ("km"), tr ("Por qué")});
  candidates_->setRootIsDecorated (false);
  candidates_->setAllColumnsShowFocus (true);
  candidates_->setUniformRowHeights (true);
  candidates_->header ()->setStretchLastSection (true);
  candidates_->setColumnWidth (0, 140);
  candidates_->setColumnWidth (1, 40);
  candidates_->setColumnWidth (2, 60);
  reply_button_->setEnabled (false);
  side_layout->addWidget (title);
  side_layout->addWidget (hint);
  side_layout->addWidget (candidates_, 1);
  side_layout->addWidget (reply_button_);
  side_layout->addWidget (psk_status_);
  psk_status_->setStyleSheet ("QLabel { color: #67e8f9; }");
  psk_status_->setWordWrap (true);

  splitter_->addWidget (canvas_);
  splitter_->addWidget (side);
  splitter_->setStretchFactor (0, 3);
  splitter_->setStretchFactor (1, 1);

  auto top = new QHBoxLayout;
  top->addWidget (summary_, 1);
  top->addWidget (cq_only_);
  top->addWidget (heard_by_);
  top->addWidget (alerts_);
  top->addWidget (age_combo_);
  auto layout = new QVBoxLayout {this};
  layout->setContentsMargins (6, 6, 6, 6);
  layout->addLayout (top);
  layout->addWidget (meter_);
  layout->addWidget (toast_);
  layout->addWidget (splitter_, 1);

  connect (age_combo_, static_cast<void (QComboBox::*) (int)> (&QComboBox::currentIndexChanged), [this] (int) {
      canvas_->set_max_age_minutes (age_combo_->currentData ().toInt ());
      update_summary ();
    });
  connect (cq_only_, &QCheckBox::toggled, [this] (bool b) {
      canvas_->set_cq_only (b);
      update_summary ();
    });
  connect (heard_by_, &QCheckBox::toggled, [this] (bool b) {
      canvas_->set_show_hearers (b);
      if (b) query_psk_reporter (); else psk_status_->clear ();
      update_summary ();
    });
  connect (candidates_, &QTreeWidget::itemSelectionChanged, [this] {
      auto items = candidates_->selectedItems ();
      reply_button_->setEnabled (!items.isEmpty ());
      canvas_->set_highlight (items.isEmpty () ? QString {} : items.first ()->data (0, Qt::UserRole).toString ());
    });
  connect (candidates_, &QTreeWidget::itemDoubleClicked, [this] (QTreeWidgetItem *, int) { reply_to_selected (); });
  connect (reply_button_, &QPushButton::clicked, [this] { reply_to_selected (); });
  connect (network_, &QNetworkAccessManager::finished, this, &MapWindow::psk_reply_finished);

  psk_timer_->setInterval (5 * 60 * 1000);
  connect (psk_timer_, &QTimer::timeout, [this] { if (heard_by_->isChecked ()) query_psk_reporter (); });
  psk_timer_->start ();

  auto timer = new QTimer {this};
  connect (timer, &QTimer::timeout, [this, timer] {
      bool busy = canvas_->tick ();
      timer->setInterval (busy ? 60 : 2000);
      if (band_of_) meter_->set_current (band_of_ ());
      meter_->refresh ();
      update_summary ();
      update_candidates ();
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
  if (!settings_->contains ("geometry") || width () < 1000) resize (1250, 820);
  if (!splitter_->restoreState (settings_->value ("splitter").toByteArray ()))
    splitter_->setSizes ({800, 450});
  age_combo_->setCurrentIndex (settings_->value ("age_index", 1).toInt ());
  canvas_->set_max_age_minutes (age_combo_->currentData ().toInt ());
  cq_only_->setChecked (settings_->value ("cq_only", false).toBool ());
  alerts_->setChecked (settings_->value ("alerts", true).toBool ());
  heard_by_->setChecked (settings_->value ("heard_by", false).toBool ());
}

void MapWindow::write_settings ()
{
  SettingsGroup g {settings_, "LiveMap"};
  settings_->setValue ("geometry", saveGeometry ());
  settings_->setValue ("splitter", splitter_->saveState ());
  settings_->setValue ("age_index", age_combo_->currentIndex ());
  settings_->setValue ("cq_only", cq_only_->isChecked ());
  settings_->setValue ("alerts", alerts_->isChecked ());
  settings_->setValue ("heard_by", heard_by_->isChecked ());
}

void MapWindow::set_home (QString const& grid)
{
  double lat, lon;
  if (grid_to_latlon (grid, lat, lon)) canvas_->set_home (lat, lon);
}

void MapWindow::set_my_call (QString const& call)
{
  bool changed = my_call_ != call;
  my_call_ = call;
  if (changed && heard_by_->isChecked ())
    {
      last_psk_query_ = {};
      query_psk_reporter ();
    }
}

void MapWindow::set_country_lookup (std::function<QString (QString const&)> f)
{
  country_of_ = std::move (f);
  load_known_countries ();
}

void MapWindow::set_band_source (std::function<QString ()> f)
{
  band_of_ = std::move (f);
}

void MapWindow::add_decode (QString const& call, QString const& grid, int snr, QString const& band,
                            bool is_cq, QString const& country, QString const& flag,
                            float cty_lat, float cty_lon_east,
                            QString const& to_call, QString const& raw_line)
{
  auto now = QDateTime::currentDateTimeUtc ();

  // ¿Alguien nos está contestando?
  if (my_call_.size () && to_call.size () && to_call != "CQ"
      && Radio::base_callsign (to_call) == Radio::base_callsign (my_call_))
    {
      auto last = replied_alerts_.value (call);
      if (!last.isValid () || last.secsTo (now) > 120)
        {
          replied_alerts_[call] = now;
          auto text = tr ("📞 ¡%1 %2 te está contestando! (%3 dB)").arg (flag, call).arg (snr);
          show_toast (text, true);
          if (alerts_->isChecked ()) notify (tr ("WSJT-X XE · ¡Te contestan!"), text, "Hero");
        }
    }

  // Quien recibe un mensaje (que no sea CQ) ya está en QSO
  if (to_call.size () && to_call != "CQ" && to_call != "QRZ" && to_call != "DE")
    canvas_->mark_addressed (to_call);

  Station s;
  s.call = call;
  s.country = country;
  s.flag = flag;
  s.band = band;
  s.snr = snr;
  bool has_grid = false;
  if (grid_to_latlon (grid, s.lat, s.lon))
    {
      s.grid = grid.toUpper ();
      has_grid = true;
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

  // Modificador del CQ ("CQ DX", "CQ NA", "CQ POTA"...)
  QString mod;
  if (is_cq && raw_line.size ())
    {
      auto words = DecodedText {raw_line}.messageWords ();
      // [2] es la primera palabra: "CQ", "CQ DX", "CQDX", "CQ POTA"...
      if (words.size () > 2 && words[2].startsWith ("CQ") && words[2].size () > 2)
        mod = words[2].mid (2).trimmed ();
    }

  auto const& st = canvas_->add (s, is_cq, raw_line, mod);
  meter_->add (band, call, st.km);
  check_new_country (call, country, flag, has_grid || st.count >= 2, band);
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
  auto hearers = canvas_->visible_hearers ();
  if (heard_by_->isChecked ())
    {
      double hfar = 0;
      for (auto const * h : hearers) hfar = std::max (hfar, h->km);
      text += hearers.isEmpty () ? tr (" · nadie te ha reportado en este rato")
        : tr (" · te oyeron %1 (hasta %2 km)").arg (hearers.size ()).arg (QLocale {}.toString (qRound (hfar)));
    }
  summary_->setText (text);
}

void MapWindow::update_candidates ()
{
  auto list = canvas_->candidates (band_of_ ? band_of_ () : QString {});

  // Si son las mismas estaciones en el mismo orden solo se actualizan los textos;
  // así no se pierde la selección ni un doble clic a medias.
  QStringList calls, current;
  for (auto const& c : list) calls << c.st->call;
  for (int i = 0; i < candidates_->topLevelItemCount (); ++i)
    current << candidates_->topLevelItem (i)->data (0, Qt::UserRole).toString ();
  if (calls != current)
    {
      QString selected;
      if (!candidates_->selectedItems ().isEmpty ())
        selected = candidates_->selectedItems ().first ()->data (0, Qt::UserRole).toString ();
      candidates_->blockSignals (true);
      candidates_->clear ();
      for (auto const& c : list)
        {
          auto item = new QTreeWidgetItem {candidates_};
          item->setData (0, Qt::UserRole, c.st->call);
          item->setTextAlignment (1, Qt::AlignRight | Qt::AlignVCenter);
          item->setTextAlignment (2, Qt::AlignRight | Qt::AlignVCenter);
          if (c.st->call == selected) item->setSelected (true);
        }
      if (list.isEmpty ())
        {
          auto item = new QTreeWidgetItem {candidates_};
          item->setText (0, tr ("(nadie llamando CQ ahorita)"));
          item->setFlags (Qt::NoItemFlags);
        }
      candidates_->blockSignals (false);
      auto items = candidates_->selectedItems ();
      reply_button_->setEnabled (!items.isEmpty ());
      canvas_->set_highlight (items.isEmpty () ? QString {} : items.first ()->data (0, Qt::UserRole).toString ());
    }
  for (int i = 0; i < list.size (); ++i)
    {
      auto const& c = list[i];
      auto item = candidates_->topLevelItem (i);
      item->setText (0, (c.star ? QString {"⭐ "} : QString {"    "}) + c.st->flag + ' ' + c.st->call);
      item->setText (1, QString::number (c.st->snr));
      item->setText (2, QLocale {}.toString (qRound (c.st->km)));
      item->setText (3, c.why.join (" · "));
      item->setToolTip (0, c.st->country);
      item->setToolTip (3, c.why.join (" · "));
      QColor fg = c.busy ? QColor {"#6b7280"} : QColor {"#e8edf3"};
      for (int k = 0; k < 4; ++k) item->setForeground (k, fg);
      if (c.star) item->setForeground (0, QColor {"#facc15"});
    }
}

void MapWindow::reply_to_selected ()
{
  auto items = candidates_->selectedItems ();
  if (items.isEmpty ()) return;
  auto st = canvas_->station (items.first ()->data (0, Qt::UserRole).toString ());
  if (!st || st->cq_raw.isEmpty ()) return;
  Q_EMIT reply_requested (st->cq_raw);
}

void MapWindow::query_psk_reporter ()
{
  if (my_call_.isEmpty ())
    {
      psk_status_->setText (tr ("▲ Falta tu indicativo en la configuración."));
      return;
    }
  auto now = QDateTime::currentDateTimeUtc ();
  // PSK Reporter pide no consultar más de una vez cada 5 minutos
  if (last_psk_query_.isValid () && last_psk_query_.secsTo (now) < 5 * 60 - 5) return;
  last_psk_query_ = now;
  QUrl url {"https://retrieve.pskreporter.info/query"};
  QUrlQuery q;
  q.addQueryItem ("senderCallsign", Radio::base_callsign (my_call_));
  q.addQueryItem ("flowStartSeconds", QString::number (-6 * 3600));
  q.addQueryItem ("rronly", "1");
  url.setQuery (q);
  QNetworkRequest request {url};
  request.setRawHeader ("User-Agent", "WSJT-X XE live map");
  network_->get (request);
  psk_status_->setText (tr ("▲ Consultando PSK Reporter…"));
}

void MapWindow::psk_reply_finished (QNetworkReply * reply)
{
  reply->deleteLater ();
  if (reply->error () != QNetworkReply::NoError)
    {
      psk_status_->setText (tr ("▲ PSK Reporter no respondió (%1). Reintento en 5 min.").arg (reply->errorString ()));
      return;
    }
  QVector<Hearer> list;
  QXmlStreamReader xml {reply->readAll ()};
  while (!xml.atEnd ())
    {
      if (xml.readNext () == QXmlStreamReader::StartElement && xml.name () == QLatin1String {"receptionReport"})
        {
          auto a = xml.attributes ();
          Hearer h;
          h.call = a.value ("receiverCallsign").toString ();
          h.grid = a.value ("receiverLocator").toString ().left (6);
          h.snr = a.value ("sNR").toInt ();
          h.band = band_for_hz (a.value ("frequency").toDouble ());
          h.when = QDateTime::fromSecsSinceEpoch (a.value ("flowStartSeconds").toLongLong (), Qt::UTC);
          if (h.call.size ()) list << h;
        }
    }
  canvas_->set_hearers (list);
  psk_status_->setText (tr ("▲ PSK Reporter: %1 reportes de tu señal en 6 h · actualizado %2")
                        .arg (list.size ())
                        .arg (QDateTime::currentDateTime ().toString ("HH:mm")));
  update_summary ();
}

// Países que ya habíamos oído: archivo propio; la primera vez se arma con ALL.TXT
bool MapWindow::is_known_country (QString const& country)
{
  load_known_countries ();
  return !known_loaded_ || known_countries_.contains (country);
}

void MapWindow::load_known_countries ()
{
  if (known_loaded_ || !country_of_) return;
  known_loaded_ = true;
  QDir dir {QStandardPaths::writableLocation (QStandardPaths::DataLocation)};
  QFile file {dir.absoluteFilePath ("paises_oidos.txt")};
  if (file.open (QIODevice::ReadOnly | QIODevice::Text))
    {
      QTextStream in {&file};
      in.setCodec ("UTF-8");
      while (!in.atEnd ())
        {
          auto line = in.readLine ().trimmed ();
          if (line.size ()) known_countries_ << line;
        }
      return;
    }
  // Primera vez: los ALL.TXT de esta edición y del WSJT-X oficial
  QStringList sources {dir.absoluteFilePath ("ALL.TXT"), dir.absoluteFilePath ("../WSJT-X/ALL.TXT")};
  QHash<QString, int> seen;
  for (auto const& path : sources)
    {
      QFile f {path};
      if (!f.open (QIODevice::ReadOnly | QIODevice::Text)) continue;
      QTextStream in {&f};
      while (!in.atEnd ())
        {
          auto parts = in.readLine ().split (' ', Qt::SkipEmptyParts);
          if (parts.size () < 8 || parts[2] != "Rx") continue;
          auto call = sender_of (parts.mid (7));
          if (!callsign_re.match (call).hasMatch ()) continue;
          ++seen[call];
        }
    }
  for (auto it = seen.cbegin (); it != seen.cend (); ++it)
    {
      if (it.value () < 2) continue;          // una sola vez puede ser una decodificación falsa
      auto country = country_of_ (it.key ());
      if (country.size ()) known_countries_ << country;
    }
  if (file.open (QIODevice::WriteOnly | QIODevice::Text))
    {
      QTextStream out {&file};
      out.setCodec ("UTF-8");
      auto list = known_countries_.values ();
      std::sort (list.begin (), list.end ());
      for (auto const& c : list) out << c << '\n';
    }
}

void MapWindow::remember_country (QString const& country)
{
  known_countries_ << country;
  QFile file {QDir {QStandardPaths::writableLocation (QStandardPaths::DataLocation)}.absoluteFilePath ("paises_oidos.txt")};
  if (file.open (QIODevice::Append | QIODevice::Text))
    {
      QTextStream out {&file};
      out.setCodec ("UTF-8");
      out << country << '\n';
    }
}

void MapWindow::check_new_country (QString const& call, QString const& country, QString const& flag,
                                   bool confident, QString const& band)
{
  if (!known_loaded_ || country.isEmpty () || known_countries_.contains (country)) return;
  if (!confident) return;                     // esperar a oírla otra vez o con cuadrícula
  remember_country (country);
  canvas_->mark_new_country (call);
  auto text = tr ("🆕 ¡País nuevo! %1 %2 — %3 en %4").arg (flag, country, call, band);
  show_toast (text);
  if (alerts_->isChecked ()) notify (tr ("WSJT-X XE · ¡País nuevo!"), tr ("%1 %2 — %3 en %4").arg (flag, country, call, band), "Glass");
}

void MapWindow::show_toast (QString const& text, bool important)
{
  // un aviso de "te contestan" no lo tapa uno de país nuevo
  if (!important && toast_important_ && toast_timer_->isActive ()) return;
  toast_important_ = important;
  toast_->setStyleSheet (important
                         ? "QLabel { background: #15803d; color: #ffffff; border-radius: 6px; padding: 6px 10px; font-weight: bold; }"
                         : "QLabel { background: #1d4f86; color: #ffffff; border-radius: 6px; padding: 6px 10px; font-weight: bold; }");
  toast_->setText (text);
  toast_->show ();
  toast_timer_->start (30 * 1000);
}

void MapWindow::notify (QString const& title, QString const& text, QString const& sound)
{
  auto esc = [] (QString s) { return s.replace ('\\', "\\\\").replace ('"', "\\\""); };
  QProcess::startDetached ("/usr/bin/osascript",
                           {"-e", QString {"display notification \"%1\" with title \"%2\" sound name \"%3\""}
                                    .arg (esc (text), esc (title), sound)});
}

#include "moc_MapWindow.cpp"
