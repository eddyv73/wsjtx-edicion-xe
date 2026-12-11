// -*- Mode: C++ -*-
// Skywave FT8: banderas emoji para entidades DXCC (prefijo principal de cty.dat)
#ifndef WSJTX_FLAGS_HPP
#define WSJTX_FLAGS_HPP

#include <QString>

namespace Flags
{
  // Código ISO 3166-1 alfa-2 ("MX", "US"...) para un prefijo principal de cty.dat
  // ("XE", "K", "3D2"...). Devuelve una cadena vacía si no se conoce.
  QString iso_for_prefix (QString const& primary_prefix);

  // Bandera emoji (🇲🇽) para un prefijo principal de cty.dat, o vacía si no se conoce.
  QString flag_for_prefix (QString const& primary_prefix);

  // Bandera emoji a partir de un código ISO alfa-2 (o "ENG", "SCT", "WLS").
  QString flag_for_iso (QString const& iso);
}

#endif
