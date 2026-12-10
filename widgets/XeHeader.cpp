#include "XeHeader.hpp"

#include <QDateTime>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>

// Barra del ciclo de 15 s (o el periodo del modo), redondeada y con color según el estado
class XeCycleBar final
  : public QWidget
{
public:
  explicit XeCycleBar (QWidget * parent) : QWidget {parent} {setFixedHeight (10);}
  void set (double fraction, QColor const& from, QColor const& to)
  {
    fraction_ = qBound (0.0, fraction, 1.0); from_ = from; to_ = to; update ();
  }
protected:
  void paintEvent (QPaintEvent *) override
  {
    QPainter p {this};
    p.setRenderHint (QPainter::Antialiasing);
    p.setPen (Qt::NoPen);
    QRectF r = rect ();
    double radius = r.height () / 2.;
    p.setBrush (QColor {0x1a, 0x20, 0x29});
    p.drawRoundedRect (r, radius, radius);
    QRectF f {r.left (), r.top (), qMax (r.height (), r.width () * fraction_), r.height ()};
    QLinearGradient g {f.topLeft (), f.topRight ()};
    g.setColorAt (0, from_); g.setColorAt (1, to_);
    p.setBrush (g);
    p.drawRoundedRect (f, radius, radius);
  }
private:
  double fraction_ {0};
  QColor from_ {0x1f, 0x8f, 0x5f};
  QColor to_ {0x3f, 0xd1, 0x8b};
};

namespace
{
  QString const chip_style {"QLabel{padding:5px 12px;border-radius:13px;background:#1a2029;color:#c9d3de;font-size:13px;font-weight:600;}"};
  QString const small_style {"QLabel{color:#8b98a8;font-size:12px;background:transparent;}"};
}

XeHeader::XeHeader (QWidget * parent)
  : QWidget {parent}
  , freq_ {new QLabel {this}}
  , band_ {new QLabel {this}}
  , mode_ {new QLabel {this}}
  , txhz_ {new QLabel {this}}
  , cycle_caption_ {new QLabel {this}}
  , cycle_left_ {new QLabel {this}}
  , bar_ {new XeCycleBar {this}}
  , clock_ {new QLabel {this}}
  , state_ {new QLabel {this}}
{
  setObjectName ("xe_header");
  setAttribute (Qt::WA_StyledBackground, true);
  setStyleSheet ("#xe_header{background:#11161d;border:1px solid #1c232d;border-radius:12px;}");
  setFixedHeight (84);

  QFont mono {"Menlo"};
  mono.setStyleHint (QFont::Monospace);

  auto * freq_box = new QVBoxLayout;
  freq_box->setSpacing (0);
  auto * freq_caption = new QLabel {tr ("Frecuencia"), this};
  freq_caption->setStyleSheet (small_style);
  QFont big {mono};
  big.setPixelSize (30);
  big.setWeight (QFont::DemiBold);
  freq_->setFont (big);
  freq_->setStyleSheet ("QLabel{color:#e6edf3;background:transparent;font-family:Menlo;font-size:30px;font-weight:600;}");
  freq_->setMinimumWidth (QFontMetrics {big}.horizontalAdvance ("00.000.000") + 6);
  freq_->setTextFormat (Qt::RichText);
  freq_box->addWidget (freq_caption);
  freq_box->addWidget (freq_);

  band_->setStyleSheet ("QLabel{padding:5px 12px;border-radius:13px;background:#1d2a3a;color:#8cc4ff;font-size:13px;font-weight:700;}");
  mode_->setStyleSheet (chip_style);
  txhz_->setStyleSheet (chip_style);
  auto * chips = new QHBoxLayout;
  chips->setSpacing (8);
  chips->addWidget (band_);
  chips->addWidget (mode_);
  chips->addWidget (txhz_);

  auto * cycle_box = new QVBoxLayout;
  cycle_box->setSpacing (8);
  auto * cycle_top = new QHBoxLayout;
  cycle_caption_->setStyleSheet (small_style);
  cycle_left_->setStyleSheet (small_style);
  cycle_left_->setFont (mono);
  cycle_top->addWidget (cycle_caption_);
  cycle_top->addStretch ();
  cycle_top->addWidget (cycle_left_);
  cycle_box->addStretch ();
  cycle_box->addLayout (cycle_top);
  cycle_box->addWidget (bar_);
  cycle_box->addStretch ();

  auto * clock_box = new QVBoxLayout;
  clock_box->setSpacing (0);
  auto * clock_caption = new QLabel {"UTC", this};
  clock_caption->setStyleSheet (small_style);
  clock_caption->setAlignment (Qt::AlignRight);
  QFont clock_font {mono};
  clock_font.setPixelSize (24);
  clock_->setFont (clock_font);
  clock_->setStyleSheet ("QLabel{color:#e6edf3;background:transparent;font-family:Menlo;font-size:24px;}");
  clock_->setMinimumWidth (QFontMetrics {clock_font}.horizontalAdvance ("00:00:00") + 4);
  clock_box->addWidget (clock_caption);
  clock_box->addWidget (clock_);

  state_->setMinimumWidth (160);
  for (auto * chip : {band_, mode_, txhz_}) chip->setSizePolicy (QSizePolicy::Fixed, QSizePolicy::Fixed);
  cycle_caption_->setMinimumWidth (40);
  cycle_caption_->setSizePolicy (QSizePolicy::Ignored, QSizePolicy::Preferred);
  state_->setAlignment (Qt::AlignCenter);
  state_->setFixedHeight (44);

  auto * row = new QHBoxLayout {this};
  row->setContentsMargins (20, 8, 20, 8);
  row->setSpacing (24);
  row->addLayout (freq_box);
  row->addLayout (chips);
  row->addLayout (cycle_box, 1);
  row->addLayout (clock_box);
  row->addWidget (state_);
}

void XeHeader::update_view (quint64 frequency_hz, QString const& band, QString const& mode,
                            int tx_audio_hz, double cycle_fraction, int seconds_left,
                            bool even_period, State state, int seconds_to_tx)
{
  // 21074000 -> "21.074" grande y ".000" tenue
  auto mhz = QString::number (frequency_hz / 1e6, 'f', 6);
  freq_->setText (QString {"%1<span style=\"color:#5d6b7c\">%2</span>"}.arg (mhz.left (mhz.size () - 3), "." + mhz.right (3)));
  band_->setText (band.isEmpty () ? "—" : band);
  band_->setVisible (!band.isEmpty ());
  mode_->setText (mode);
  txhz_->setText (tr ("TX %1 Hz").arg (tx_audio_hz));
  for (auto * chip : {band_, mode_, txhz_})   // que los chips nunca se recorten
    {
      QFont f = chip->font ();
      f.setPixelSize (13);
      f.setWeight (QFont::DemiBold);
      chip->setFixedWidth (QFontMetrics {f}.horizontalAdvance (chip->text ()) + 30);
    }
  clock_->setText (QDateTime::currentDateTimeUtc ().toString ("hh:mm:ss"));
  cycle_left_->setText (tr ("faltan %1 s").arg (seconds_left));

  blink_ = !blink_;
  QString pill;
  QString caption = tr ("Ciclo · periodo %1").arg (even_period ? tr ("par") : tr ("impar"));
  switch (state)
    {
    case State::OnAir:
    case State::Tuning:
      bar_->set (cycle_fraction, {0xb3, 0x20, 0x2f}, {0xff, 0x4d, 0x5e});
      pill = QString {"QLabel{border-radius:12px;font-size:16px;font-weight:800;color:#ffffff;background:%1;border:2px solid #ff6b7a;}"}
        .arg (blink_ ? "#e5384b" : "#b3202f");
      state_->setText (state == State::Tuning ? tr ("● AFINANDO") : tr ("● AL AIRE"));
      caption = tr ("Transmitiendo");
      break;
    case State::Ready:
      bar_->set (cycle_fraction, {0x1f, 0x5f, 0xbf}, {0x4a, 0xa3, 0xff});
      pill = "QLabel{border-radius:12px;font-size:15px;font-weight:700;color:#8cc4ff;background:#121f31;border:1px solid #2b5281;}";
      state_->setText (tr ("● ARMADO · %1 s").arg (seconds_to_tx));
      break;
    case State::Receiving:
      bar_->set (cycle_fraction, {0x1f, 0x8f, 0x5f}, {0x3f, 0xd1, 0x8b});
      pill = "QLabel{border-radius:12px;font-size:15px;font-weight:700;color:#3fd18b;background:#132a24;border:1px solid #25704f;}";
      state_->setText (tr ("● Recibiendo"));
      break;
    case State::Idle:
      bar_->set (cycle_fraction, {0x2a, 0x34, 0x41}, {0x4a, 0x55, 0x63});
      pill = "QLabel{border-radius:12px;font-size:15px;font-weight:700;color:#8b98a8;background:#1a2029;border:1px solid #2a3441;}";
      state_->setText (tr ("Sin escuchar"));
      break;
    }
  cycle_caption_->setText (caption);
  if (state != last_state_ || state == State::OnAir || state == State::Tuning)
    {
      state_->setStyleSheet (pill);
      last_state_ = state;
    }
}
