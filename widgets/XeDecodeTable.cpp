#include "XeDecodeTable.hpp"

#include <cmath>
#include <QTableWidget>
#include <QHeaderView>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QEvent>
#include <algorithm>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QFontDatabase>
#include <QMenu>
#include <QClipboard>
#include <QGuiApplication>
#include <QDesktopServices>
#include <QUrl>

namespace
{
  enum Roles {SnrRole = Qt::UserRole + 1, KindRole, RawRole, NewRole, SuspectRole};
  enum Cols {ColUtc, ColSnr, ColDt, ColHz, ColCall, ColMsg, ColCountry, ColKm, ColCount};

  QColor const ink {0xe6, 0xed, 0xf3};
  QColor const dim {0x6e, 0x7c, 0x8c};
  QColor const soft {0x9a, 0xa7, 0xb6};
  QColor const green {0x3f, 0xd1, 0x8b};
  QColor const amber {0xff, 0xb5, 0x47};
  QColor const rose {0xff, 0x8a, 0x8a};
  QColor const blue {0x8c, 0xc4, 0xff};

  QColor snr_colour (int snr) {return snr >= -10 ? green : snr >= -17 ? amber : rose;}

  bool grid_to_latlon (QString g, double& lat, double& lon)
  {
    g = g.trimmed ().toUpper ();
    if (g.size () < 4 || g.left (4) == "RR73") return false;
    auto c = [&] (int i) {return g[i].unicode ();};
    if (c (0) < 'A' || c (0) > 'R' || c (1) < 'A' || c (1) > 'R'
        || c (2) < '0' || c (2) > '9' || c (3) < '0' || c (3) > '9') return false;
    lon = (c (0) - 'A') * 20. - 180. + (c (2) - '0') * 2. + 1.;
    lat = (c (1) - 'A') * 10. - 90. + (c (3) - '0') + .5;
    return true;
  }

  double km_between (double la1, double lo1, double la2, double lo2)
  {
    auto r = [] (double d) {return d * M_PI / 180.;};
    double a = std::sin (r (la2 - la1) / 2) * std::sin (r (la2 - la1) / 2)
      + std::cos (r (la1)) * std::cos (r (la2)) * std::sin (r (lo2 - lo1) / 2) * std::sin (r (lo2 - lo1) / 2);
    return 6371. * 2 * std::atan2 (std::sqrt (a), std::sqrt (1 - a));
  }

  void chip (QPainter& p, QRect& r, QString const& text, QColor const& bg, QColor const& fg)
  {
    QFont f = p.font ();
    QFont b {f};
    b.setPixelSize (11);
    b.setBold (true);
    b.setFamily (QFont {}.defaultFamily ());
    p.setFont (b);
    int w = QFontMetrics {b}.horizontalAdvance (text) + 14;
    QRect c {r.left (), r.center ().y () - 9, w, 18};
    p.setPen (Qt::NoPen);
    p.setBrush (bg);
    p.drawRoundedRect (c, 5, 5);
    p.setPen (fg);
    p.drawText (c, Qt::AlignCenter, text);
    p.setFont (f);
    r.setLeft (c.right () + 8);
  }

  // Dibuja la barrita de señal y los chips de "CQ", "Te contesta" y "País nuevo"
  class Delegate final : public QStyledItemDelegate
  {
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint (QPainter * p, QStyleOptionViewItem const& option, QModelIndex const& index) const override
    {
      auto kind = index.data (KindRole).toString ();
      if (kind == "sep" || (index.column () != ColSnr && index.column () != ColMsg))
        {
          // Selección con el mismo azul oscuro en todas las celdas (macOS pinta su azul chillón)
          QStyleOptionViewItem o {option};
          if (o.state & QStyle::State_Selected)
            {
              p->fillRect (o.rect, QColor {0x1d, 0x2a, 0x3a});
              o.state &= ~(QStyle::State_Selected | QStyle::State_HasFocus);
            }
          QStyledItemDelegate::paint (p, o, index);
          return;
        }
      p->save ();
      p->setRenderHint (QPainter::Antialiasing);
      QStyleOptionViewItem o {option};
      initStyleOption (&o, index);
      auto bg = index.data (Qt::BackgroundRole);
      if (option.state & QStyle::State_Selected) p->fillRect (option.rect, QColor {0x1d, 0x2a, 0x3a});
      else if (bg.isValid ()) p->fillRect (option.rect, bg.value<QBrush> ());
      QRect r = option.rect.adjusted (8, 0, -6, 0);
      p->setFont (o.font);
      if (index.column () == ColSnr)
        {
          int snr = index.data (SnrRole).toInt ();
          auto col = snr_colour (snr);
          QRect track {r.left (), r.center ().y () - 3, 40, 6};
          p->setPen (Qt::NoPen);
          p->setBrush (QColor {0x1f, 0x27, 0x32});
          p->drawRoundedRect (track, 3, 3);
          double frac = qBound (0.08, (snr + 24) / 34., 1.);
          p->setBrush (col);
          p->drawRoundedRect (QRectF (track.left (), track.top (), track.width () * frac, track.height ()), 3, 3);
          p->setPen (col);
          QFont f = o.font; f.setBold (true); p->setFont (f);
          p->drawText (r.adjusted (48, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                       (snr > 0 ? "+" : "") + QString::number (snr));
        }
      else
        {
          if (kind == "me") chip (*p, r, QObject::tr ("Te contesta"), green, QColor {0x06, 0x14, 0x0d});
          else if (kind == "cq") chip (*p, r, "CQ", QColor {0x3a, 0x2e, 0x14}, amber);
          p->setPen (kind == "me" ? QColor {0xbf, 0xf3, 0xda} : kind == "cq" ? ink : soft);
          QString text = index.data ().toString ();
          QFontMetrics fm {o.font};
          int text_w = fm.horizontalAdvance (text);
          bool is_new = index.data (NewRole).toBool ();
          bool suspect = index.data (SuspectRole).toBool ();
          if (suspect) p->setPen (dim);
          p->drawText (r, Qt::AlignVCenter | Qt::AlignLeft, fm.elidedText (text, Qt::ElideRight, r.width ()));
          if (suspect && r.width () > text_w + 100)
            {
              QRect n = r.adjusted (text_w + 10, 0, 0, 0);
              chip (*p, n, QObject::tr ("⚠ ¿Falsa?"), QColor {0x2a, 0x22, 0x14}, amber);
            }
          else if (is_new && r.width () > text_w + 90)
            {
              QRect n = r.adjusted (text_w + 10, 0, 0, 0);
              chip (*p, n, QObject::tr ("País nuevo"), QColor {0x15, 0x2a, 0x45}, blue);
            }
        }
      p->restore ();
    }
  };
}

XeDecodeTable::XeDecodeTable (QWidget * parent)
  : QFrame {parent}
  , table_ {new QTableWidget {0, ColCount, this}}
  , count_ {new QLabel {this}}
{
  setObjectName ("xe_decodes_card");
  setStyleSheet ("#xe_decodes_card{background:#11161d;border:1px solid #1c232d;border-radius:14px;}"
                 "#xe_decodes_card QLabel{background:transparent;}");

  auto * title = new QLabel {tr ("Actividad de la banda"), this};
  title->setStyleSheet ("QLabel{color:#e6edf3;font-size:15px;font-weight:600;}");
  count_->setStyleSheet ("QLabel{color:#8b98a8;font-size:13px;}");
  auto * top = new QHBoxLayout;
  top->setContentsMargins (16, 12, 16, 10);
  top->addWidget (title);
  top->addStretch ();
  top->addWidget (count_);

  table_->setHorizontalHeaderLabels ({"UTC", tr ("Señal"), "DT", "Hz", tr ("Estación"), tr ("Mensaje"), tr ("País"), tr ("Distancia")});
  table_->verticalHeader ()->hide ();
  table_->verticalHeader ()->setDefaultSectionSize (30);
  table_->setShowGrid (false);
  table_->setSelectionBehavior (QAbstractItemView::SelectRows);
  table_->setSelectionMode (QAbstractItemView::SingleSelection);
  table_->setEditTriggers (QAbstractItemView::NoEditTriggers);
  table_->setFocusPolicy (Qt::NoFocus);
  table_->setWordWrap (false);
  table_->setItemDelegate (new Delegate {table_});
  auto * h = table_->horizontalHeader ();
  h->setHighlightSections (false);
  h->setDefaultAlignment (Qt::AlignLeft | Qt::AlignVCenter);
  // Todas las columnas se pueden arrastrar (incluido el borde Mensaje|País);
  // fit_columns () reparte el ancho para que la tabla siempre llene la vista sin salirse.
  static int const widths[] = {96, 100, 60, 60, 150, 0, 150, 100};
  if (auto * hk = table_->horizontalHeaderItem (ColKm)) hk->setTextAlignment (Qt::AlignRight | Qt::AlignVCenter);
  h->setStretchLastSection (false);
  h->setMinimumSectionSize (44);
  h->setSectionsMovable (false);
  for (int c = 0; c < ColCount; ++c)
    {
      h->setSectionResizeMode (c, QHeaderView::Interactive);
      if (c != ColMsg) table_->setColumnWidth (c, widths[c]);
    }
  table_->setHorizontalScrollBarPolicy (Qt::ScrollBarAsNeeded);
  table_->setTextElideMode (Qt::ElideRight);
  table_->viewport ()->installEventFilter (this);
  connect (h, &QHeaderView::sectionResized, this, [this] (int c, int, int) {fit_columns (c);});
  // Doble clic en el encabezado: regresa las columnas a su tamaño normal
  connect (h, &QHeaderView::sectionDoubleClicked, this, [this] (int) {
      fitting_ = true;
      for (int c = 0; c < ColCount; ++c) if (c != ColMsg) table_->setColumnWidth (c, widths[c]);
      fitting_ = false;
      fit_columns ();
    });
  h->setToolTip (tr ("Arrastra el borde para ajustar una columna · doble clic para restablecer"));
  QFont mono = QFontDatabase::systemFont (QFontDatabase::FixedFont);
  mono.setPixelSize (13);
  table_->setFont (mono);
  table_->setStyleSheet (
    "QTableWidget{background:#11161d;border:none;color:#e6edf3;font-family:Menlo;font-size:13px;selection-background-color:#1d2a3a;outline:0;}"
    "QTableWidget::item{border-bottom:1px solid #161c24;padding-left:6px;padding-right:6px;}"
    "QHeaderView::section{background:#11161d;color:#6e7c8c;border:none;border-top:1px solid #1c232d;"
    "border-bottom:1px solid #1c232d;padding:6px 8px;font-size:12px;}"
    "QScrollBar:vertical{background:#11161d;width:10px;margin:0;}"
    "QScrollBar::handle:vertical{background:#2a3441;border-radius:5px;min-height:30px;}"
    "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}");

  auto * box = new QVBoxLayout {this};
  box->setContentsMargins (1, 1, 1, 8);
  box->setSpacing (0);
  box->addLayout (top);
  box->addWidget (table_);

  connect (table_, &QTableWidget::cellDoubleClicked, [this] (int row, int) {
      auto raw = table_->item (row, ColUtc) ? table_->item (row, ColUtc)->data (RawRole).toString () : QString {};
      if (raw.size ()) Q_EMIT reply_requested (raw);
    });
  // Clic derecho: menú con acciones sobre la estación de esa fila
  table_->setContextMenuPolicy (Qt::CustomContextMenu);
  connect (table_, &QWidget::customContextMenuRequested, [this] (QPoint const& pos) {
      int row = table_->rowAt (pos.y ());
      auto * first = row >= 0 ? table_->item (row, ColUtc) : nullptr;
      if (!first) return;
      auto raw = first->data (RawRole).toString ();
      if (raw.isEmpty ()) return;                    // fila separadora
      table_->selectRow (row);
      auto call = table_->item (row, ColCall) ? table_->item (row, ColCall)->text ().trimmed () : QString {};
      call = call.section (' ', -1);                 // quita la bandera
      auto msg = table_->item (row, ColMsg) ? table_->item (row, ColMsg)->text ().trimmed () : QString {};
      bool cq = first->data (KindRole).toString () == "cq";

      QMenu menu {this};
      menu.setStyleSheet ("QMenu{background:#161b22;color:#e6edf3;border:1px solid #2a3441;padding:6px;}"
                          "QMenu::item{padding:7px 22px;border-radius:6px;}"
                          "QMenu::item:selected{background:#1d3a5f;}"
                          "QMenu::item:disabled{color:#5c6876;}"
                          "QMenu::separator{height:1px;background:#2a3441;margin:5px 8px;}");
      auto * title = menu.addAction (call.size () ? call : tr ("Estación"));
      title->setEnabled (false);
      menu.addSeparator ();
      auto * reply = menu.addAction (cq ? tr ("📞  Contestarle (saludar)") : tr ("📞  Llamarle"));
      reply->setToolTip (tr ("Igual que doble clic: arma los mensajes para esta estación."));
      menu.addSeparator ();
      auto * copy_call = menu.addAction (tr ("📋  Copiar indicativo"));
      auto * copy_msg = menu.addAction (tr ("📋  Copiar mensaje"));
      auto * qrz = menu.addAction (tr ("🔎  Buscar en QRZ.com"));
      copy_call->setEnabled (call.size ());
      qrz->setEnabled (call.size ());

      auto * chosen = menu.exec (table_->viewport ()->mapToGlobal (pos));
      if (chosen == reply) Q_EMIT reply_requested (raw);
      else if (chosen == copy_call) QGuiApplication::clipboard ()->setText (call);
      else if (chosen == copy_msg) QGuiApplication::clipboard ()->setText (msg);
      else if (chosen == qrz) QDesktopServices::openUrl (QUrl {"https://www.qrz.com/db/" + call});
    });

  count_->setText (tr ("Doble clic en una fila para contestarle · clic derecho para más opciones"));
}

void XeDecodeTable::set_home (QString const& grid)
{
  have_home_ = grid_to_latlon (grid, home_lat_, home_lon_);
}

void XeDecodeTable::set_my_call (QString const& call)
{
  my_call_ = call.section ('/', 0, 0).toUpper ();
  if (call.contains ('/')) my_call_ = call.toUpper ();
}

void XeDecodeTable::set_known_country (std::function<bool (QString const&)> f)
{
  known_country_ = f;
}

void XeDecodeTable::clear_rows ()
{
  table_->setRowCount (0);
  last_period_.clear ();
  last_sep_.clear ();
}

void XeDecodeTable::add_separator (QString const& text)
{
  int row = table_->rowCount ();
  table_->insertRow (row);
  auto * it = new QTableWidgetItem {text};
  it->setData (KindRole, "sep");
  it->setForeground (dim);
  it->setTextAlignment (Qt::AlignCenter);
  QFont f = table_->font (); f.setPixelSize (11); it->setFont (f);
  it->setBackground (QColor {0x0f, 0x13, 0x19});
  table_->setItem (row, 0, it);
  table_->setSpan (row, 0, 1, ColCount);
  table_->setRowHeight (row, 22);
}

void XeDecodeTable::trim ()
{
  while (table_->rowCount () > 600) table_->removeRow (0);
}

void XeDecodeTable::add_decode (QString const& call, QString const& grid, int snr, QString const& band,
                                bool is_cq, QString const& country, QString const& flag,
                                float cty_lat, float cty_lon_east,
                                QString const& to_call, QString const& raw_line)
{
  // "004015 -17  0.2 1708 ~  N6TJL KB9AVX R-13"
  static QRegularExpression const re {R"(^\s*(\d{4,6})\s+(-?\d+)\s+(-?\d+\.\d)\s+(\d+)\s+\S+\s+(.*)$)"};
  auto line = raw_line.left (raw_line.indexOf (QChar::Nbsp)).trimmed ();
  auto m = re.match (line);
  if (!m.hasMatch ()) return;
  QString utc = m.captured (1);
  QString msg = m.captured (5).trimmed ();
  msg.remove (QRegularExpression {R"(\s+a\d\s*$)"});

  auto * bar = table_->verticalScrollBar ();
  bool at_bottom = bar->value () >= bar->maximum () - 4;

  if (utc != last_period_)
    {
      last_period_ = utc;
      period_count_ = 0;
    }
  // Separador solo cuando cambia el minuto o la banda (no en cada ciclo de 15 s)
  QString sep_key = utc.left (4) + '|' + band;
  if (sep_key != last_sep_)
    {
      last_sep_ = sep_key;
      add_separator (QString {"%1:%2 UTC · %3"}.arg (utc.left (2), utc.mid (2, 2), band));
    }
  ++period_count_;
  count_->setText (tr ("%1 estaciones este ciclo · doble clic para contestar").arg (period_count_));

  QString kind;
  QString first = to_call.toUpper ();
  if (my_call_.size () && (first == my_call_ || first.section ('/', 0, 0) == my_call_)) kind = "me";
  else if (is_cq) kind = "cq";

  // ¿Sospechosa? La cuadrícula queda muy lejos del país que dice su indicativo
  // (típico de una decodificación falsa armada con ruido).
  bool suspect = false;
  {
    double glat, glon;
    if (grid_to_latlon (grid, glat, glon) && !std::isnan (cty_lat) && !std::isnan (cty_lon_east)
        && km_between (glat, glon, cty_lat, cty_lon_east) > 4000.)
      suspect = true;
  }
  bool is_new = false;
  if (country.size () && known_country_ && !suspect)
    {
      if (new_this_session_.contains (country)) is_new = true;
      else if (!known_country_ (country)) {new_this_session_ << country; is_new = true;}
    }


  QString km;
  bool km_approx = false;
  double lat, lon;
  if (have_home_)
    {
      if (!grid_to_latlon (grid, lat, lon)) {lat = cty_lat; lon = cty_lon_east; km_approx = true;}
      if ((!km_approx || country.size ()) && !std::isnan (lat) && !std::isnan (lon))
        km = (km_approx ? "~" : "") + QLocale {QLocale::English}.toString (qRound (km_between (home_lat_, home_lon_, lat, lon))) + " km";
    }
  QString utc_show = utc.size () == 6 ? utc.left (2) + ':' + utc.mid (2, 2) + ':' + utc.mid (4, 2) : utc;

  int row = table_->rowCount ();
  table_->insertRow (row);
  QColor row_bg = kind == "me" ? QColor {0x16, 0x35, 0x2a} : is_new ? QColor {0x12, 0x1d, 0x2c} : QColor {0x11, 0x16, 0x1d};
  auto put = [&] (int col, QString const& text, QColor const& fg, Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter) {
    auto * it = new QTableWidgetItem {text};
    it->setForeground (fg);
    it->setBackground (row_bg);
    it->setTextAlignment (align);
    it->setData (KindRole, kind);
    table_->setItem (row, col, it);
    return it;
  };
  put (ColUtc, utc_show, dim)->setData (RawRole, raw_line);
  put (ColSnr, QString {}, snr_colour (snr))->setData (SnrRole, snr);
  put (ColDt, m.captured (3), dim);
  put (ColHz, m.captured (4), soft);
  auto * c = put (ColCall, (flag.size () ? flag + "  " : QString {}) + call, kind == "me" ? green : ink);
  QFont bold = QFontDatabase::systemFont (QFontDatabase::GeneralFont);
  bold.setPixelSize (13); bold.setBold (true);
  c->setFont (bold);
  auto * mi = put (ColMsg, msg, ink);
  mi->setData (NewRole, is_new);
  mi->setData (SuspectRole, suspect);
  if (suspect) mi->setToolTip (tr ("Posible decodificación falsa: su cuadrícula queda a más de 4,000 km del país de su indicativo."));
  QFont plain = bold; plain.setBold (false);
  put (ColCountry, country, QColor {0xc9, 0xd3, 0xde})->setFont (plain);
  auto * ki = put (ColKm, km, km_approx ? dim : soft, Qt::AlignRight | Qt::AlignVCenter);
  if (km_approx && km.size ())
    ki->setToolTip (tr ("Aproximada: esta estación no mandó su cuadrícula, se usa el centro de su país."));
  Q_UNUSED (snr);
  trim ();
  if (at_bottom) table_->scrollToBottom ();
}

bool XeDecodeTable::eventFilter (QObject * o, QEvent * e)
{
  if (o == table_->viewport () && e->type () == QEvent::Resize) fit_columns ();
  return QFrame::eventFilter (o, e);
}

void XeDecodeTable::fit_columns (int changed)
{
  if (fitting_) return;
  fitting_ = true;
  int avail = table_->viewport ()->width ();
  auto others = [this] (int skip1, int skip2) {
    int w = 0;
    for (int c = 0; c < ColCount; ++c) if (c != skip1 && c != skip2) w += table_->columnWidth (c);
    return w;
  };
  int const min_msg = 140, min_country = 60;
  if (changed == ColMsg)
    {
      // Arrastraron el borde entre Mensaje y País: País cede o toma ese espacio
      int country = std::max (min_country, avail - others (ColMsg, ColCountry) - table_->columnWidth (ColMsg));
      table_->setColumnWidth (ColCountry, country);
      table_->setColumnWidth (ColMsg, std::max (min_msg, avail - others (ColMsg, -1)));
    }
  else
    {
      table_->setColumnWidth (ColMsg, std::max (min_msg, avail - others (ColMsg, -1)));
    }
  fitting_ = false;
}
