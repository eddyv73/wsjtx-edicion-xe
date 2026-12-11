// Skywave FT8: cabecera tipo tablero (frecuencia, banda, modo, ciclo, hora UTC y estado)
#ifndef XE_HEADER_HPP__
#define XE_HEADER_HPP__

#include <QWidget>
#include <QString>

class QLabel;
class XeCycleBar;

class XeHeader final
  : public QWidget
{
  Q_OBJECT

public:
  enum class State {Idle, Receiving, Ready, OnAir, Tuning};

  explicit XeHeader (QWidget * parent = nullptr);

  // frequency_hz: frecuencia del radio; cycle_fraction 0..1 del periodo actual;
  // seconds_left: lo que falta del periodo (o para transmitir, en Ready)
  void update_view (quint64 frequency_hz, QString const& band, QString const& mode,
                    int tx_audio_hz, double cycle_fraction, int seconds_left,
                    bool even_period, State state, int seconds_to_tx);

private:
  QLabel * freq_;
  QLabel * band_;
  QLabel * mode_;
  QLabel * txhz_;
  QLabel * cycle_caption_;
  QLabel * cycle_left_;
  XeCycleBar * bar_;
  QLabel * clock_;
  QLabel * state_;
  State last_state_ {State::Idle};
  bool blink_ {false};
};

#endif
