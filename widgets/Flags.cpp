// Skywave FT8: banderas emoji para entidades DXCC
#include "Flags.hpp"

#include <QHash>

namespace
{
  // Prefijo principal de cty.dat -> código ISO 3166-1 alfa-2.
  // Las islas y territorios usan su propio código si existe; si no, el del país.
  // "ENG", "SCT" y "WLS" son banderas de subdivisión del Reino Unido.
  QHash<QString, QString> const & table ()
  {
    static QHash<QString, QString> const t {
      {"1A", "IT"}, {"1S", "VN"}, {"3A", "MC"}, {"3B6", "MU"}, {"3B8", "MU"}, {"3B9", "MU"},
      {"3C", "GQ"}, {"3C0", "GQ"}, {"3D2", "FJ"}, {"3D2/c", "FJ"}, {"3D2/r", "FJ"}, {"3DA", "SZ"},
      {"3V", "TN"}, {"3W", "VN"}, {"3X", "GN"}, {"3Y/b", "BV"}, {"3Y/p", "NO"}, {"4J", "AZ"},
      {"4L", "GE"}, {"4O", "ME"}, {"4S", "LK"}, {"4U1I", "CH"}, {"4U1U", "UN"}, {"4U1V", "AT"},
      {"4W", "TL"}, {"4X", "IL"}, {"5A", "LY"}, {"5B", "CY"}, {"5H", "TZ"}, {"5N", "NG"},
      {"5R", "MG"}, {"5T", "MR"}, {"5U", "NE"}, {"5V", "TG"}, {"5W", "WS"}, {"5X", "UG"},
      {"5Z", "KE"}, {"6W", "SN"}, {"6Y", "JM"}, {"7O", "YE"}, {"7P", "LS"}, {"7Q", "MW"},
      {"7X", "DZ"}, {"8P", "BB"}, {"8Q", "MV"}, {"8R", "GY"}, {"9A", "HR"}, {"9G", "GH"},
      {"9H", "MT"}, {"9J", "ZM"}, {"9K", "KW"}, {"9L", "SL"}, {"9M2", "MY"}, {"9M6", "MY"},
      {"9N", "NP"}, {"9Q", "CD"}, {"9U", "BI"}, {"9V", "SG"}, {"9X", "RW"}, {"9Y", "TT"},
      {"A2", "BW"}, {"A3", "TO"}, {"A4", "OM"}, {"A5", "BT"}, {"A6", "AE"}, {"A7", "QA"},
      {"A9", "BH"}, {"AP", "PK"}, {"BS7", "CN"}, {"BV", "TW"}, {"BV9P", "TW"}, {"BY", "CN"},
      {"C2", "NR"}, {"C3", "AD"}, {"C5", "GM"}, {"C6", "BS"}, {"C9", "MZ"}, {"CE", "CL"},
      {"CE0X", "CL"}, {"CE0Y", "CL"}, {"CE0Z", "CL"}, {"CE9", "AQ"}, {"CM", "CU"}, {"CN", "MA"},
      {"CP", "BO"}, {"CT", "PT"}, {"CT3", "PT"}, {"CU", "PT"}, {"CX", "UY"}, {"CY0", "CA"},
      {"CY9", "CA"}, {"D2", "AO"}, {"D4", "CV"}, {"D6", "KM"}, {"DL", "DE"}, {"DU", "PH"},
      {"E3", "ER"}, {"E4", "PS"}, {"E5/n", "CK"}, {"E5/s", "CK"}, {"E6", "NU"}, {"E7", "BA"},
      {"EA", "ES"}, {"EA6", "ES"}, {"EA8", "IC"}, {"EA9", "EA"}, {"EI", "IE"}, {"EK", "AM"},
      {"EL", "LR"}, {"EP", "IR"}, {"ER", "MD"}, {"ES", "EE"}, {"ET", "ET"}, {"EU", "BY"},
      {"EX", "KG"}, {"EY", "TJ"}, {"EZ", "TM"}, {"F", "FR"}, {"FG", "GP"}, {"FH", "YT"},
      {"FJ", "BL"}, {"FK", "NC"}, {"FK/c", "NC"}, {"FM", "MQ"}, {"FO", "PF"}, {"FO/a", "PF"},
      {"FO/c", "CP"}, {"FO/m", "PF"}, {"FP", "PM"}, {"FR", "RE"}, {"FS", "MF"}, {"FT/g", "TF"},
      {"FT/j", "TF"}, {"FT/t", "TF"}, {"FT/w", "TF"}, {"FT/x", "TF"}, {"FT/z", "TF"}, {"FW", "WF"},
      {"FY", "GF"}, {"G", "ENG"}, {"GD", "IM"}, {"GI", "GB"}, {"GJ", "JE"}, {"GM", "SCT"},
      {"GM/s", "SCT"}, {"GU", "GG"}, {"GW", "WLS"}, {"H4", "SB"}, {"H40", "SB"}, {"HA", "HU"},
      {"HB", "CH"}, {"HB0", "LI"}, {"HC", "EC"}, {"HC8", "EC"}, {"HH", "HT"}, {"HI", "DO"},
      {"HK", "CO"}, {"HK0/a", "CO"}, {"HK0/m", "CO"}, {"HL", "KR"}, {"HP", "PA"}, {"HR", "HN"},
      {"HS", "TH"}, {"HV", "VA"}, {"HZ", "SA"}, {"I", "IT"}, {"IG9", "IT"}, {"IS", "IT"},
      {"IT9", "IT"}, {"J2", "DJ"}, {"J3", "GD"}, {"J5", "GW"}, {"J6", "LC"}, {"J7", "DM"},
      {"J8", "VC"}, {"JA", "JP"}, {"JD/m", "JP"}, {"JD/o", "JP"}, {"JT", "MN"}, {"JW", "SJ"},
      {"JW/b", "SJ"}, {"JX", "SJ"}, {"JY", "JO"}, {"K", "US"}, {"KG4", "US"}, {"KH0", "MP"},
      {"KH1", "UM"}, {"KH2", "GU"}, {"KH3", "UM"}, {"KH4", "UM"}, {"KH5", "UM"}, {"KH6", "US"},
      {"KH7K", "US"}, {"KH8", "AS"}, {"KH8/s", "AS"}, {"KH9", "UM"}, {"KL", "US"}, {"KP1", "UM"},
      {"KP2", "VI"}, {"KP4", "PR"}, {"KP5", "PR"}, {"LA", "NO"}, {"LU", "AR"}, {"LX", "LU"},
      {"LY", "LT"}, {"LZ", "BG"}, {"OA", "PE"}, {"OD", "LB"}, {"OE", "AT"}, {"OH", "FI"},
      {"OH0", "AX"}, {"OJ0", "AX"}, {"OK", "CZ"}, {"OM", "SK"}, {"ON", "BE"}, {"OX", "GL"},
      {"OY", "FO"}, {"OZ", "DK"}, {"P2", "PG"}, {"P4", "AW"}, {"P5", "KP"}, {"PA", "NL"},
      {"PJ2", "CW"}, {"PJ4", "BQ"}, {"PJ5", "BQ"}, {"PJ7", "SX"}, {"PY", "BR"}, {"PY0F", "BR"},
      {"PY0S", "BR"}, {"PY0T", "BR"}, {"PZ", "SR"}, {"R1FJ", "RU"}, {"S0", "EH"}, {"S2", "BD"},
      {"S5", "SI"}, {"S7", "SC"}, {"S9", "ST"}, {"SM", "SE"}, {"SP", "PL"}, {"ST", "SD"},
      {"SU", "EG"}, {"SV", "GR"}, {"SV/a", "GR"}, {"SV5", "GR"}, {"SV9", "GR"}, {"T2", "TV"},
      {"T30", "KI"}, {"T31", "KI"}, {"T32", "KI"}, {"T33", "KI"}, {"T5", "SO"}, {"T7", "SM"},
      {"T8", "PW"}, {"TA", "TR"}, {"TA1", "TR"}, {"TF", "IS"}, {"TG", "GT"}, {"TI", "CR"},
      {"TI9", "CR"}, {"TJ", "CM"}, {"TK", "FR"}, {"TL", "CF"}, {"TN", "CG"}, {"TR", "GA"},
      {"TT", "TD"}, {"TU", "CI"}, {"TY", "BJ"}, {"TZ", "ML"}, {"UA", "RU"}, {"UA2", "RU"},
      {"UA9", "RU"}, {"UK", "UZ"}, {"UN", "KZ"}, {"UR", "UA"}, {"V2", "AG"}, {"V3", "BZ"},
      {"V4", "KN"}, {"V5", "NA"}, {"V6", "FM"}, {"V7", "MH"}, {"V8", "BN"}, {"VE", "CA"},
      {"VK", "AU"}, {"VK0H", "HM"}, {"VK0M", "AU"}, {"VK9C", "CC"}, {"VK9L", "AU"}, {"VK9M", "AU"},
      {"VK9N", "NF"}, {"VK9W", "AU"}, {"VK9X", "CX"}, {"VP2E", "AI"}, {"VP2M", "MS"}, {"VP2V", "VG"},
      {"VP5", "TC"}, {"VP6", "PN"}, {"VP6/d", "PN"}, {"VP8", "FK"}, {"VP8/g", "GS"}, {"VP8/h", "AQ"},
      {"VP8/o", "AQ"}, {"VP8/s", "GS"}, {"VP9", "BM"}, {"VQ9", "IO"}, {"VR", "HK"}, {"VU", "IN"},
      {"VU4", "IN"}, {"VU7", "IN"}, {"XE", "MX"}, {"XF4", "MX"}, {"XT", "BF"}, {"XU", "KH"},
      {"XW", "LA"}, {"XX9", "MO"}, {"XZ", "MM"}, {"YA", "AF"}, {"YB", "ID"}, {"YI", "IQ"},
      {"YJ", "VU"}, {"YK", "SY"}, {"YL", "LV"}, {"YN", "NI"}, {"YO", "RO"}, {"YS", "SV"},
      {"YU", "RS"}, {"YV", "VE"}, {"YV0", "VE"}, {"Z2", "ZW"}, {"Z3", "MK"}, {"Z6", "XK"},
      {"Z8", "SS"}, {"ZA", "AL"}, {"ZB", "GI"}, {"ZC4", "CY"}, {"ZD7", "SH"}, {"ZD8", "AC"},
      {"ZD9", "TA"}, {"ZF", "KY"}, {"ZK3", "TK"}, {"ZL", "NZ"}, {"ZL7", "NZ"}, {"ZL8", "NZ"},
      {"ZL9", "NZ"}, {"ZP", "PY"}, {"ZS", "ZA"}, {"ZS8", "ZA"},
    };
    return t;
  }

  // Banderas de subdivisión (Inglaterra, Escocia, Gales): 🏴 + etiquetas + cancelación
  QString tag_flag (char const * tag)
  {
    QString s;
    char32_t black_flag = 0x1F3F4;
    s += QString::fromUcs4 (&black_flag, 1);
    for (char const * p = tag; *p; ++p)
      {
        char32_t c = 0xE0000 + static_cast<unsigned char> (*p);
        s += QString::fromUcs4 (&c, 1);
      }
    char32_t cancel = 0xE007F;
    s += QString::fromUcs4 (&cancel, 1);
    return s;
  }
}

QString Flags::iso_for_prefix (QString const& primary_prefix)
{
  QString p {primary_prefix.trimmed ()};
  if (p.startsWith ('*')) p.remove (0, 1);
  return table ().value (p);
}

QString Flags::flag_for_iso (QString const& iso)
{
  if (iso == "ENG") return tag_flag ("gbeng");
  if (iso == "SCT") return tag_flag ("gbsct");
  if (iso == "WLS") return tag_flag ("gbwls");
  if (iso.size () != 2) return {};
  QString s;
  for (auto ch : iso.toUpper ())
    {
      if (ch < 'A' || ch > 'Z') return {};
      char32_t c = 0x1F1E6 + (ch.unicode () - 'A');   // símbolo indicador regional
      s += QString::fromUcs4 (&c, 1);
    }
  return s;
}

QString Flags::flag_for_prefix (QString const& primary_prefix)
{
  return flag_for_iso (iso_for_prefix (primary_prefix));
}
