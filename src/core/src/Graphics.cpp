// Charset, sprite, character screen and map projects (see c64core/Graphics.hpp).

#include "c64core/Graphics.hpp"
#include "c64core/PixelOps.hpp"

#include <algorithm>

namespace c64 {
namespace {

namespace id {
constexpr std::uint16_t CharsetProject = 0x1340;
constexpr std::uint16_t CharsetInfo = 0x1341;
constexpr std::uint16_t CharsetChar = 0x1342;
constexpr std::uint16_t CharsetColorSettings = 0x1343;
constexpr std::uint16_t CharsetPlayground = 0x1344;
constexpr std::uint16_t CharsetExport = 0x1345;
constexpr std::uint16_t CharsetCategory = 0x1346;
constexpr std::uint16_t SpritesetProject = 0x13E0;
constexpr std::uint16_t SpritesetInfo = 0x13E1;
constexpr std::uint16_t SpritesetSprite = 0x13E2;
constexpr std::uint16_t SpritesetLayer = 0x1400;
constexpr std::uint16_t SpritesetLayerEntry = 0x1401;
constexpr std::uint16_t SpritesetLayerInfo = 0x1402;
constexpr std::uint16_t MulticolorData = 0x1500;
constexpr std::uint16_t Palette = 0x1502;
}  // namespace id

Palette readPalette(ByteReader& r) {
  Palette p;
  const std::int32_t n = r.i32();
  for (std::int32_t i = 0; i < n && !r.atEnd(); ++i) p.colors.push_back(r.u32());
  p.name = r.str();
  if (p.name.empty()) p.name = "Default";
  return p;
}

void writePalette(ByteWriter& out, const Palette& p) {
  ByteWriter w;
  w.i32(static_cast<std::int32_t>(p.colors.size()));
  for (auto c : p.colors) w.u32(c);
  w.str(p.name);
  appendChunk(out, id::Palette, w.data());
}

bool fail(std::string* error, const char* msg) {
  if (error) *error = msg;
  return false;
}

// version 1 playground cells were u16: low byte char, high byte color
std::uint32_t upgradePlaygroundCell(std::uint16_t v) { return static_cast<std::uint32_t>((v & 0xFF) | ((v & 0xFF00) << 8)); }

}  // namespace

Palette Palette::c64() {
  Palette p;
  p.name = "Default C64";
  p.colors = {0xff000000, 0xffffffff, 0xff8B4131, 0xff7BBDC5, 0xff8B41AC, 0xff6AAC41, 0xff3931A4, 0xffD5DE73, 0xff945A20,
              0xff5A4100, 0xffBD736A, 0xff525252, 0xff838383, 0xffACEE8B, 0xff7B73DE, 0xffACACAC, 0xff80ff80};
  return p;
}

namespace {
// Generated from the palette tables of C64 Studio (VIC-20, MEGA65 and Commander X16).
const std::uint32_t kVic20[16] = {
    0xFF000000u, 0xFFFFFFFFu, 0xFF9E3135u, 0xFF67E7E1u, 0xFFB140C3u, 0xFF62E35Bu, 0xFF4637BFu, 0xFFD9E847u,
    0xFFBD6D26u, 0xFFE3BB98u, 0xFFDCA6A8u, 0xFFB7F7F4u, 0xFFDFA7E8u, 0xFFB4F4B0u, 0xFFA69EE2u, 0xFFF5FCACu,
};
const std::uint32_t kMega65[256] = {
    0xFF000000u, 0xFFF0F0F0u, 0xFFF00000u, 0xFF00F0F0u, 0xFFF000F0u, 0xFF00F000u, 0xFF0000F0u, 0xFFF0F000u, 0xFFF06000u,
    0xFFA04000u, 0xFFF07070u, 0xFF505050u, 0xFF808080u, 0xFF90F090u, 0xFF9090F0u, 0xFFB0B0B0u, 0xFFE00000u, 0xFFF05000u,
    0xFFF0B000u, 0xFFE0E000u, 0xFF70F000u, 0xFF60E060u, 0xFF00E030u, 0xFF00F090u, 0xFF00D0D0u, 0xFF0090F0u, 0xFF0030F0u,
    0xFF0000E0u, 0xFF7000F0u, 0xFFC000F0u, 0xFFF000B0u, 0xFFF03060u, 0xFF7C7C7Cu, 0xFF6C6C6Cu, 0xFFA2A2A2u, 0xFF9A9A9Au,
    0xFFABABABu, 0xFFBCBCBCu, 0xFFCDCDCDu, 0xFFD4D4D4u, 0xFFDBDBDBu, 0xFFE5E5E5u, 0xFFC4C4C4u, 0xFF939393u, 0xFF8C8C8Cu,
    0xFF3A4665u, 0xFF394B76u, 0xFF3A486Fu, 0xFF727272u, 0xFFB3B3B3u, 0xFFFFFFFFu, 0xFF5C5C5Cu, 0xFF545454u, 0xFFF4F4F4u,
    0xFF385190u, 0xFF347CFFu, 0xFF3574FFu, 0xFFECECECu, 0xFF3667E7u, 0xFF366FFFu, 0xFF366AD9u, 0xFF3764D9u, 0xFF402334u,
    0xFF335C39u, 0xFF39443Bu, 0xFF411D3Bu, 0xFF2A8139u, 0xFF0CFF36u, 0xFF12F337u, 0xFF306D3Au, 0xFF18D437u, 0xFF14E937u,
    0xFF10FB37u, 0xFF16E037u, 0xFF2F1E3Du, 0xFF4D4D38u, 0xFF454539u, 0xFF1C1B3Fu, 0xFF929630u, 0xFFFDFF24u, 0xFFEEF425u,
    0xFFF3F624u, 0xFF696A35u, 0xFF342D35u, 0xFF111040u, 0xFFFFFF1Fu, 0xFF5F6036u, 0xFF1D2140u, 0xFF323A3Eu, 0xFF213945u,
    0xFF713F27u, 0xFFCC460Au, 0xFFB8440Bu, 0xFF673E2Bu, 0xFF2A3A41u, 0xFF4F3C34u, 0xFFE84700u, 0xFFFC4900u, 0xFFEA4700u,
    0xFF193848u, 0xFF89411Du, 0xFFD64600u, 0xFFD84600u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
    0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u,
};
const std::uint32_t kCommanderX16[256] = {
    0xFF000000u, 0xFFF0F0F0u, 0xFF800000u, 0xFFA0F0E0u, 0xFFC040C0u, 0xFF00C050u, 0xFF0000A0u, 0xFFE0E070u, 0xFFD08050u,
    0xFF604000u, 0xFFF07070u, 0xFF303030u, 0xFF707070u, 0xFFA0F060u, 0xFF0080F0u, 0xFFB0B0B0u, 0xFF000000u, 0xFF101010u,
    0xFF202020u, 0xFF303030u, 0xFF404040u, 0xFF505050u, 0xFF606060u, 0xFF707070u, 0xFF808080u, 0xFF909090u, 0xFFA0A0A0u,
    0xFFB0B0B0u, 0xFFC0C0C0u, 0xFFD0D0D0u, 0xFFE0E0E0u, 0xFFF0F0F0u, 0xFF201010u, 0xFF403030u, 0xFF604040u, 0xFF806060u,
    0xFFA08080u, 0xFFC09090u, 0xFFF0B0B0u, 0xFF201010u, 0xFF402020u, 0xFF603030u, 0xFF804040u, 0xFFA05050u, 0xFFC06060u,
    0xFFF07070u, 0xFF200000u, 0xFF401010u, 0xFF601010u, 0xFF802020u, 0xFFA02020u, 0xFFC03030u, 0xFFF03030u, 0xFF200000u,
    0xFF400000u, 0xFF600000u, 0xFF800000u, 0xFFA00000u, 0xFFC00000u, 0xFFF00000u, 0xFF202010u, 0xFF404030u, 0xFF606040u,
    0xFF808060u, 0xFFA0A080u, 0xFFC0C090u, 0xFFF0E0B0u, 0xFF201010u, 0xFF403020u, 0xFF605030u, 0xFF807040u, 0xFFA09050u,
    0xFFC0B060u, 0xFFF0D070u, 0xFF201000u, 0xFF403010u, 0xFF605010u, 0xFF806020u, 0xFFA08020u, 0xFFC0A030u, 0xFFF0C030u,
    0xFF201000u, 0xFF403000u, 0xFF604000u, 0xFF806000u, 0xFFA08000u, 0xFFC09000u, 0xFFF0B000u, 0xFF102010u, 0xFF304030u,
    0xFF506040u, 0xFF708060u, 0xFF90A080u, 0xFFB0C090u, 0xFFD0F0B0u, 0xFF102010u, 0xFF304020u, 0xFF406030u, 0xFF608040u,
    0xFF80A050u, 0xFF90C060u, 0xFFB0F070u, 0xFF102000u, 0xFF204010u, 0xFF406010u, 0xFF508020u, 0xFF60A020u, 0xFF80C030u,
    0xFF90F030u, 0xFF102000u, 0xFF204000u, 0xFF306000u, 0xFF408000u, 0xFF50A000u, 0xFF60C000u, 0xFF70F000u, 0xFF102010u,
    0xFF304030u, 0xFF406050u, 0xFF608060u, 0xFF80A080u, 0xFF90C0A0u, 0xFFB0F0C0u, 0xFF102010u, 0xFF204020u, 0xFF306040u,
    0xFF408050u, 0xFF50A060u, 0xFF60C080u, 0xFF70F090u, 0xFF002000u, 0xFF104010u, 0xFF106020u, 0xFF208030u, 0xFF20A040u,
    0xFF30C050u, 0xFF30F060u, 0xFF002000u, 0xFF004010u, 0xFF006010u, 0xFF008020u, 0xFF00A020u, 0xFF00C030u, 0xFF00F030u,
    0xFF102020u, 0xFF304040u, 0xFF406060u, 0xFF608080u, 0xFF80A0A0u, 0xFF90C0C0u, 0xFFB0F0F0u, 0xFF102020u, 0xFF204040u,
    0xFF306060u, 0xFF408080u, 0xFF50A0A0u, 0xFF60C0C0u, 0xFF70F0F0u, 0xFF002020u, 0xFF104040u, 0xFF106060u, 0xFF208080u,
    0xFF20A0A0u, 0xFF30C0C0u, 0xFF30F0F0u, 0xFF002020u, 0xFF004040u, 0xFF006060u, 0xFF008080u, 0xFF00A0A0u, 0xFF00C0C0u,
    0xFF00F0F0u, 0xFF101020u, 0xFF303040u, 0xFF405060u, 0xFF606080u, 0xFF8080A0u, 0xFF90A0C0u, 0xFFB0C0F0u, 0xFF101020u,
    0xFF202040u, 0xFF304060u, 0xFF405080u, 0xFF5060A0u, 0xFF6080C0u, 0xFF7090F0u, 0xFF000020u, 0xFF101040u, 0xFF102060u,
    0xFF203080u, 0xFF2040A0u, 0xFF3050C0u, 0xFF3060F0u, 0xFF000020u, 0xFF001040u, 0xFF001060u, 0xFF002080u, 0xFF0020A0u,
    0xFF0030C0u, 0xFF0030F0u, 0xFF101020u, 0xFF303040u, 0xFF504060u, 0xFF706080u, 0xFF9080A0u, 0xFFB090C0u, 0xFFD0B0F0u,
    0xFF101020u, 0xFF302040u, 0xFF403060u, 0xFF604080u, 0xFF8050A0u, 0xFF9060C0u, 0xFFB070F0u, 0xFF100020u, 0xFF201040u,
    0xFF401060u, 0xFF502080u, 0xFF6020A0u, 0xFF8030C0u, 0xFF9030F0u, 0xFF100020u, 0xFF200040u, 0xFF300060u, 0xFF400080u,
    0xFF5000A0u, 0xFF6000C0u, 0xFF7000F0u, 0xFF201020u, 0xFF403040u, 0xFF604060u, 0xFF806080u, 0xFFA080A0u, 0xFFC090C0u,
    0xFFF0B0E0u, 0xFF201010u, 0xFF402030u, 0xFF603050u, 0xFF804070u, 0xFFA05090u, 0xFFC060B0u, 0xFFF070D0u, 0xFF200010u,
    0xFF401030u, 0xFF601050u, 0xFF802060u, 0xFFA02080u, 0xFFC030A0u, 0xFFF030C0u, 0xFF200010u, 0xFF400030u, 0xFF600040u,
    0xFF800060u, 0xFFA00080u, 0xFFC00090u, 0xFFF000B0u,
};

// The TED's 128 colors (index = luminance * 16 + color)
const std::uint32_t kTed[128] = {
    0xFF000000u, 0xFF2C2C2Cu, 0xFF621307u, 0xFF00424Cu, 0xFF510378u, 0xFF004E00u, 0xFF27188Eu, 0xFF303E00u, 0xFF582100u,
    0xFF463000u, 0xFF244400u, 0xFF630448u, 0xFF004E0Cu, 0xFF0E2784u, 0xFF33118Eu, 0xFF184800u, 0xFF000000u, 0xFF3B3B3Bu,
    0xFF702419u, 0xFF00505Au, 0xFF601685u, 0xFF125D00u, 0xFF36289Bu, 0xFF3F4C00u, 0xFF663100u, 0xFF553F00u, 0xFF345200u,
    0xFF711656u, 0xFF005C1Du, 0xFF1F3691u, 0xFF42229Bu, 0xFF285700u, 0xFF000000u, 0xFF424242u, 0xFF772C21u, 0xFF055861u,
    0xFF661E8Cu, 0xFF1B6400u, 0xFF3E30A2u, 0xFF475400u, 0xFF6D3900u, 0xFF5C4700u, 0xFF3B5900u, 0xFF771F5Du, 0xFF046325u,
    0xFF273E98u, 0xFF492AA1u, 0xFF305E00u, 0xFF000000u, 0xFF515151u, 0xFF843B31u, 0xFF17656Fu, 0xFF742E99u, 0xFF2B7100u,
    0xFF4C3FAFu, 0xFF556200u, 0xFF7A4709u, 0xFF6A5500u, 0xFF4A6700u, 0xFF852F6Bu, 0xFF177135u, 0xFF364CA5u, 0xFF5739AEu,
    0xFF3F6B00u, 0xFF000000u, 0xFF7A7A7Au, 0xFFAC665Cu, 0xFF468E97u, 0xFF9C5AC0u, 0xFF57992Eu, 0xFF766AD5u, 0xFF7E8A13u,
    0xFFA2713Au, 0xFF927E20u, 0xFF748F14u, 0xFFAC5A93u, 0xFF459960u, 0xFF6276CBu, 0xFF8064D4u, 0xFF6A9419u, 0xFF000000u,
    0xFF959595u, 0xFFC58178u, 0xFF62A8B1u, 0xFFB675D9u, 0xFF73B34Cu, 0xFF9185EDu, 0xFF99A433u, 0xFFBB8C57u, 0xFFAC993Eu,
    0xFF8FAA34u, 0xFFC676ADu, 0xFF62B37Bu, 0xFF7D91E4u, 0xFF9B80EDu, 0xFF85AE38u, 0xFF000000u, 0xFFAFAFAFu, 0xFFDE9B93u,
    0xFF7DC2CAu, 0xFFCF90F2u, 0xFF8DCD68u, 0xFFAB9FFFu, 0xFFB3BE51u, 0xFFD5A673u, 0xFFC6B35Bu, 0xFFA9C351u, 0xFFDF91C7u,
    0xFF7DCC96u, 0xFF97ABFDu, 0xFFB59AFFu, 0xFF9FC755u, 0xFF000000u, 0xFFFFFFFFu, 0xFFFFCFC6u, 0xFFB2F4FCu, 0xFFFFC4FFu,
    0xFFC1FE9Du, 0xFFDDD2FFu, 0xFFE5F088u, 0xFFFFD9A8u, 0xFFF7E591u, 0xFFDBF588u, 0xFFFFC4F9u, 0xFFB1FEC9u, 0xFFCBDDFFu,
    0xFFE7CDFFu, 0xFFD2F98Cu,
};
// The C128 VDC's 16 RGBI colors, in the VDC's order (the files swap 7 and 8)
const std::uint32_t kC128Vdc[16] = {
    0xFF000000u, 0xFF555555u, 0xFF0000AAu, 0xFF5555FFu, 0xFF00AA00u, 0xFF55FF55u, 0xFF00AAAAu, 0xFF55FFFFu,
    0xFFAA0000u, 0xFFFF5555u, 0xFFAA00AAu, 0xFFFF55FFu, 0xFFAA5500u, 0xFFFFFF55u, 0xFFAAAAAAu, 0xFFFFFFFFu,
};

Palette fromTable(const char* name, const std::uint32_t* table, std::size_t n) {
  Palette p;
  p.name = name;
  p.colors.assign(table, table + n);
  return p;
}
}  // namespace

Palette Palette::vic20() { return fromTable("Default VIC20", kVic20, 16); }
Palette Palette::mega65() { return fromTable("Default Mega65", kMega65, 256); }
Palette Palette::commanderX16() { return fromTable("Default Commander X16", kCommanderX16, 256); }
Palette Palette::ted() { return fromTable("Default TED", kTed, 128); }
Palette Palette::c128Vdc() { return fromTable("Default C128 VDC", kC128Vdc, 16); }

int charBytesForMode(TextCharMode mode) {
  switch (mode) {
    case TextCharMode::Mega65FCM:
    case TextCharMode::Mega65FCM16Bit:
    case TextCharMode::Mega65NCM:
      return 64;
    case TextCharMode::VIC20_8x16:
    case TextCharMode::CBM7x0:
    case TextCharMode::NES:
      return 16;
    default:
      return 8;
  }
}

int colorsForMode(TextCharMode mode) {
  switch (mode) {
    case TextCharMode::Mega65Hires:
    case TextCharMode::Mega65ECM:
    case TextCharMode::Mega65FCM:
    case TextCharMode::Mega65FCM16Bit:
      return 256;
    case TextCharMode::TEDHires:
    case TextCharMode::TEDMulticolor:
    case TextCharMode::TEDECM:
      return 128;   // luminance * 16 + color
    default:
      return 16;
  }
}

Palette defaultPaletteForMode(TextCharMode mode) {
  switch (mode) {
    case TextCharMode::VIC20:
    case TextCharMode::VIC20_8x16:
      return Palette::vic20();
    case TextCharMode::Mega65Hires:
    case TextCharMode::Mega65ECM:
    case TextCharMode::Mega65FCM:
    case TextCharMode::Mega65FCM16Bit:
    case TextCharMode::Mega65NCM:
      return Palette::mega65();
    case TextCharMode::X16Hires:
      return Palette::commanderX16();
    case TextCharMode::TEDHires:
    case TextCharMode::TEDMulticolor:
    case TextCharMode::TEDECM:
      return Palette::ted();
    case TextCharMode::C128VDCHires:
      return Palette::c128Vdc();
    default:
      return Palette::c64();
  }
}

const char* textCharModeName(TextCharMode mode) {
  switch (mode) {
    case TextCharMode::Hires:
      return "C64 hires";
    case TextCharMode::Multicolor:
      return "C64 multicolor";
    case TextCharMode::ECM:
      return "C64 ECM";
    case TextCharMode::Mega65FCM:
      return "MEGA65 full color (FCM)";
    case TextCharMode::Mega65FCM16Bit:
      return "MEGA65 full color 16-bit";
    case TextCharMode::VIC20:
      return "VIC-20 8x8";
    case TextCharMode::Mega65Hires:
      return "MEGA65 hires";
    case TextCharMode::Mega65ECM:
      return "MEGA65 ECM";
    case TextCharMode::Mega65NCM:
      return "MEGA65 nibble color (NCM)";
    case TextCharMode::X16Hires:
      return "Commander X16 hires";
    case TextCharMode::C128VDCHires:
      return "C128 VDC hires";
    case TextCharMode::NES:
      return "NES";
    case TextCharMode::VIC20_8x16:
      return "VIC-20 8x16";
    case TextCharMode::TEDHires:
      return "TED hires";
    case TextCharMode::TEDMulticolor:
      return "TED multicolor";
    case TextCharMode::TEDECM:
      return "TED ECM";
    case TextCharMode::CBM7x0:
      return "CBM-II 7x0 8x14";
    default:
      return "unknown";
  }
}

// ======================================================================= charset

CharsetProject CharsetProject::createDefault() {
  CharsetProject p;
  p.chars.assign(256, CharsetChar{Bytes(8, 0), 1, 0, {}});
  p.playground.assign(16 * 16, 0x10000u | 0x20u);
  p.palettes.push_back(Palette::c64());
  return p;
}

std::optional<CharsetProject> CharsetProject::parse(const Bytes& file, std::string* error) {
  ByteReader in(file);
  const std::uint32_t version = in.u32();
  CharsetProject p;

  if (version == 1) {
    constexpr int kChars = 256;
    in.str();   // name
    in.str();   // charset filename
    p.chars.assign(kChars, CharsetChar{});
    for (auto& c : p.chars) c.color = static_cast<std::uint8_t>(in.i32());
    bool anyMulticolor = false;
    for (auto& c : p.chars) {
      const auto m = static_cast<TextCharMode>(in.u8());
      if (m == TextCharMode::Multicolor && c.color >= 8) anyMulticolor = true;
    }
    p.colors.background = in.i32();
    p.colors.multicolor1 = in.i32();
    p.colors.multicolor2 = in.i32();
    in.block(kChars * 8 * 4);   // obsolete tile colors/chars
    in.i32();                   // generic multicolor
    in.block(64);               // test bed
    const Bytes bitmap = in.block(kChars * 8);
    for (int i = 0; i < kChars; ++i) {
      const std::size_t off = static_cast<std::size_t>(i) * 8;
      if (off + 8 <= bitmap.size()) p.chars[i].data.assign(bitmap.begin() + off, bitmap.begin() + off + 8);
      else p.chars[i].data.assign(8, 0);
    }
    in.u32();                   // used tiles
    p.exportFilename = in.str();
    in.str();
    in.str();
    in.str();   // obsolete export paths
    p.categories.clear();
    const std::int32_t catCount = in.i32();
    for (std::int32_t i = 0; i < catCount && !in.atEnd(); ++i) {
      in.i32();
      p.categories.push_back(in.str());
    }
    if (p.categories.empty()) p.categories.push_back("Uncategorized");
    for (auto& c : p.chars) {
      c.category = in.i32();
      if (c.category < 0 || c.category >= static_cast<std::int32_t>(p.categories.size())) c.category = 0;
    }
    p.exportCount = std::max(in.i32(), kChars);
    p.showGrid = in.i32() != 0;
    p.exportStart = in.i32();
    p.colors.bgColor4 = in.i32();
    std::int32_t w = in.i32(), h = in.i32();
    if (w * h < 256) {
      w = 16;
      h = 16;
    }
    p.playgroundWidth = w;
    p.playgroundHeight = h;
    for (std::int32_t i = 0; i < w * h; ++i) p.playground.push_back(upgradePlaygroundCell(in.u16()));
    p.mode = static_cast<TextCharMode>(in.i32());
    if (anyMulticolor) p.mode = TextCharMode::Multicolor;
    p.palettes.push_back(Palette::c64());
    return p;
  }

  if (version != 2) {
    fail(error, "Unsupported charset project version");
    return std::nullopt;
  }

  p.categories.clear();
  while (auto chunk = readChunk(in)) {
    if (chunk->type != id::CharsetProject) continue;
    ByteReader cr(chunk->data);
    while (auto sub = readChunk(cr)) {
      ByteReader r(sub->data);
      switch (sub->type) {
        case id::CharsetInfo:
          p.mode = static_cast<TextCharMode>(r.i32());
          r.i32();   // total number of characters (derived from the char chunks)
          p.showGrid = (r.i32() & 1) == 1;
          p.name = r.str();
          break;
        case id::CharsetColorSettings: {
          p.colors.background = r.i32();
          p.colors.multicolor1 = r.i32();
          p.colors.multicolor2 = r.i32();
          p.colors.bgColor4 = r.i32();
          p.colors.activePalette = r.i32();
          const std::int32_t maps = r.i32();
          for (std::int32_t i = 0; i < maps && !r.atEnd(); ++i) {
            std::vector<std::int32_t> m;
            const std::int32_t n = r.i32();
            for (std::int32_t j = 0; j < n && !r.atEnd(); ++j) m.push_back(r.i32());
            p.colors.paletteIndexMapping.push_back(std::move(m));
          }
          p.colors.paletteMappingIndex = r.i32();
          break;
        }
        case id::Palette:
          p.palettes.push_back(readPalette(r));
          break;
        case id::CharsetExport:
          p.exportStart = r.i32();
          p.exportCount = r.i32();
          p.exportFilename = r.str();
          break;
        case id::CharsetChar: {
          CharsetChar c;
          r.i32();   // obsolete per-char mode
          c.color = static_cast<std::uint8_t>(r.i32());
          c.category = r.i32();
          c.data = r.block(static_cast<std::size_t>(std::max(0, r.i32())));
          c.name = r.str();
          p.chars.push_back(std::move(c));
          break;
        }
        case id::CharsetCategory:
          p.categories.push_back(r.str());
          break;
        case id::CharsetPlayground:
          p.playgroundWidth = r.i32();
          p.playgroundHeight = r.i32();
          p.playground.clear();
          for (std::int32_t i = 0; i < p.playgroundWidth * p.playgroundHeight; ++i) p.playground.push_back(r.u32());
          break;
        default:
          break;
      }
    }
  }
  return p;
}

Bytes CharsetProject::serialize() const {
  ByteWriter proj;
  {
    ByteWriter w;
    w.i32(static_cast<std::int32_t>(mode));
    w.i32(static_cast<std::int32_t>(chars.size()));
    w.i32(showGrid ? 1 : 0);
    w.str(name);
    appendChunk(proj, id::CharsetInfo, w.data());
  }
  {
    ByteWriter w;
    w.i32(colors.background);
    w.i32(colors.multicolor1);
    w.i32(colors.multicolor2);
    w.i32(colors.bgColor4);
    w.i32(colors.activePalette);
    w.i32(static_cast<std::int32_t>(colors.paletteIndexMapping.size()));
    for (const auto& m : colors.paletteIndexMapping) {
      w.i32(static_cast<std::int32_t>(m.size()));
      for (auto v : m) w.i32(v);
    }
    w.i32(colors.paletteMappingIndex);
    appendChunk(proj, id::CharsetColorSettings, w.data());
  }
  for (const auto& pal : palettes) writePalette(proj, pal);
  {
    ByteWriter w;
    w.i32(exportStart);
    w.i32(exportCount);
    w.str(exportFilename);
    appendChunk(proj, id::CharsetExport, w.data());
  }
  for (const auto& c : chars) {
    ByteWriter w;
    w.i32(0);
    w.i32(c.color);
    w.i32(c.category);
    w.i32(static_cast<std::int32_t>(c.data.size()));
    w.bytes(c.data);
    w.str(c.name);
    appendChunk(proj, id::CharsetChar, w.data());
  }
  for (const auto& cat : categories) {
    ByteWriter w;
    w.str(cat);
    appendChunk(proj, id::CharsetCategory, w.data());
  }
  {
    ByteWriter w;
    w.i32(playgroundWidth);
    w.i32(playgroundHeight);
    for (auto v : playground) w.u32(v);
    appendChunk(proj, id::CharsetPlayground, w.data());
  }
  ByteWriter out;
  out.u32(2);
  appendChunk(out, id::CharsetProject, proj.data());
  return out.take();
}

Bytes CharsetProject::bitmapData(int start, int count) const {
  Bytes out;
  const int bytes = charBytesForMode(mode);
  if (start < 0 || count < 0 || start + count > static_cast<int>(chars.size())) return out;
  for (int i = start; i < start + count; ++i) {
    Bytes d = chars[i].data;
    d.resize(static_cast<std::size_t>(bytes), 0);
    out.insert(out.end(), d.begin(), d.end());
  }
  return out;
}

Bytes CharsetProject::colorData(int start, int count) const {
  Bytes out;
  if (start < 0 || count < 0 || start + count > static_cast<int>(chars.size())) return out;
  for (int i = start; i < start + count; ++i) out.push_back(static_cast<std::uint8_t>(chars[i].color));
  return out;
}

// ======================================================================= sprites

SpriteProject SpriteProject::createDefault() {
  SpriteProject p;
  p.sprites.assign(256, Sprite{});
  p.palettes.push_back(Palette::c64());
  return p;
}

std::optional<SpriteProject> SpriteProject::parse(const Bytes& file, std::string* error) {
  ByteReader in(file);
  const std::uint32_t version = in.u32();
  SpriteProject p;

  if (version == 2) {
    while (auto chunk = readChunk(in)) {
      if (chunk->type != id::SpritesetProject) {
        fail(error, "Unexpected chunk in sprite project");
        return std::nullopt;
      }
      ByteReader cr(chunk->data);
      while (auto sub = readChunk(cr)) {
        ByteReader r(sub->data);
        switch (sub->type) {
          case id::SpritesetInfo:
            p.totalSprites = r.i32();
            p.name = r.str();
            p.exportFilename = r.str();
            p.exportStart = r.i32();
            p.exportCount = r.i32();
            break;
          case id::MulticolorData:
            p.projectMode = r.i32();
            p.background = r.i32();
            p.multicolor1 = r.i32();
            p.multicolor2 = r.i32();
            break;
          case id::Palette:
            p.palettes.push_back(readPalette(r));
            break;
          case id::SpritesetSprite: {
            Sprite s;
            s.mode = r.i32();
            s.tileMode = r.i32();
            s.color = static_cast<std::uint8_t>(r.i32());
            s.width = r.i32();
            s.height = r.i32();
            s.data = r.block(static_cast<std::size_t>(std::max(0, r.i32())));
            s.activePalette = r.i32();
            s.paletteOffset = r.i32();
            p.sprites.push_back(std::move(s));
            break;
          }
          case id::SpritesetLayer: {
            SpriteLayer layer;
            while (auto lc = readChunk(r)) {
              ByteReader lr(lc->data);
              if (lc->type == id::SpritesetLayerEntry) {
                SpriteLayerEntry e;
                e.index = lr.i32();
                e.color = lr.i32();
                e.x = lr.i32();
                e.y = lr.i32();
                e.expandX = lr.i32() != 0;
                e.expandY = lr.i32() != 0;
                layer.sprites.push_back(e);
              } else if (lc->type == id::SpritesetLayerInfo) {
                layer.name = lr.str();
                layer.background = lr.i32();
                layer.delayMs = lr.i32();
              }
            }
            p.layers.push_back(std::move(layer));
            break;
          }
          default:
            break;
        }
      }
    }
    return p;
  }

  if (version > 2) {
    fail(error, "Unsupported sprite project version");
    return std::nullopt;
  }

  // versions 0 and 1
  const std::int32_t count = version >= 1 ? in.i32() : 256;
  if (count < 0 || count > 4096) {
    fail(error, "Corrupt sprite project");
    return std::nullopt;
  }
  p.sprites.assign(static_cast<std::size_t>(count), Sprite{});
  in.str();   // name
  for (auto& s : p.sprites) {
    s.color = static_cast<std::uint8_t>(in.i32());
    if (s.color == 255) s.color = 1;
  }
  for (auto& s : p.sprites) {
    s.mode = in.u8();
    s.tileMode = s.mode == 1 ? 1 : 0;   // multicolor sprites / hires
  }
  p.background = in.i32();
  p.multicolor1 = in.i32();
  p.multicolor2 = in.i32();
  in.u32();   // generic multicolor
  for (auto& s : p.sprites) {
    Bytes d = in.block(64);
    d.resize(63, 0);   // 64-byte slots on disk; the file keeps the 63 bitmap bytes
    s.data = std::move(d);
  }
  p.exportCount = in.i32();
  p.exportFilename = in.str();
  in.str();   // export path
  for (std::int32_t i = 0; i < count; ++i) in.str();   // descriptions
  const std::int32_t testCount = in.i32();
  for (std::int32_t i = 0; i < testCount && !in.atEnd(); ++i) {
    in.i32();
    in.u8();
    in.u8();
    in.i32();
    in.i32();
  }
  while (auto chunk = readChunk(in)) {
    if (chunk->type != id::SpritesetLayer) continue;
    SpriteLayer layer;
    ByteReader r(chunk->data);
    while (auto lc = readChunk(r)) {
      ByteReader lr(lc->data);
      if (lc->type == id::SpritesetLayerEntry) {
        SpriteLayerEntry e;
        e.index = lr.i32();
        e.color = lr.u8();
        e.x = lr.i32();
        e.y = lr.i32();
        e.expandX = lr.u8() != 0;
        e.expandY = lr.u8() != 0;
        layer.sprites.push_back(e);
      } else if (lc->type == id::SpritesetLayerInfo) {
        layer.name = lr.str();
        layer.background = lr.u8();
        layer.delayMs = lr.i32();
      }
    }
    p.layers.push_back(std::move(layer));
  }
  if (p.sprites.size() > 256) p.sprites.resize(256);
  p.totalSprites = static_cast<std::int32_t>(p.sprites.size());
  p.palettes.push_back(Palette::c64());
  return p;
}

Bytes SpriteProject::serialize() const {
  ByteWriter proj;
  {
    ByteWriter w;
    w.i32(totalSprites);
    w.str(name);
    w.str(exportFilename);
    w.i32(exportStart);
    w.i32(exportCount);
    appendChunk(proj, id::SpritesetInfo, w.data());
  }
  {
    // the format truncates these to a byte before writing them as int
    ByteWriter w;
    w.i32(static_cast<std::uint8_t>(projectMode));
    w.i32(static_cast<std::uint8_t>(background));
    w.i32(static_cast<std::uint8_t>(multicolor1));
    w.i32(static_cast<std::uint8_t>(multicolor2));
    appendChunk(proj, id::MulticolorData, w.data());
  }
  for (const auto& pal : palettes) writePalette(proj, pal);
  for (const auto& s : sprites) {
    ByteWriter w;
    w.i32(s.mode);
    w.i32(s.tileMode);
    w.i32(s.color);
    w.i32(s.width);
    w.i32(s.height);
    w.i32(static_cast<std::int32_t>(s.data.size()));
    w.bytes(s.data);
    w.i32(s.activePalette);
    w.i32(s.paletteOffset);
    appendChunk(proj, id::SpritesetSprite, w.data());
  }
  for (const auto& layer : layers) {
    ByteWriter lw;
    {
      ByteWriter w;
      w.str(layer.name);
      w.i32(static_cast<std::uint8_t>(layer.background));
      w.i32(layer.delayMs);
      appendChunk(lw, id::SpritesetLayerInfo, w.data());
    }
    for (const auto& e : layer.sprites) {
      ByteWriter w;
      w.i32(e.index);
      w.i32(static_cast<std::uint8_t>(e.color));
      w.i32(e.x);
      w.i32(e.y);
      w.i32(e.expandX ? 1 : 0);
      w.i32(e.expandY ? 1 : 0);
      appendChunk(lw, id::SpritesetLayerEntry, w.data());
    }
    appendChunk(proj, id::SpritesetLayer, lw.data());
  }
  ByteWriter out;
  out.u32(2);
  appendChunk(out, id::SpritesetProject, proj.data());
  return out.take();
}

Bytes SpriteProject::spriteData(int start, int count) const {
  Bytes out;
  if (start < 0 || count < 0 || start + count > static_cast<int>(sprites.size())) return out;
  const std::size_t stride = static_cast<std::size_t>(c64::sprites::stride(projectMode));
  const std::size_t used = static_cast<std::size_t>(c64::sprites::usedBytes(projectMode));
  for (int i = start; i < start + count; ++i) {
    Bytes d = sprites[i].data;
    d.resize(used, 0);   // only the pixels; the padding is always zero
    d.resize(stride, 0);
    out.insert(out.end(), d.begin(), d.end());
  }
  return out;
}

}  // namespace c64

// ======================================================================= character screens

namespace c64 {
namespace {
namespace sid {
constexpr std::uint16_t ProjectInfo = 0x1200;
constexpr std::uint16_t Screen = 0x1201;
constexpr std::uint16_t ScreenInfo = 0x1202;
constexpr std::uint16_t CharData = 0x1300;
constexpr std::uint16_t ColorData = 0x1301;
constexpr std::uint16_t MulticolorData = 0x1500;
constexpr std::uint16_t CharsetData = 0x1501;
}  // namespace sid

std::vector<std::uint32_t> readCellHalves(ByteReader& r, int bytesPerCell) {
  std::vector<std::uint32_t> v;
  while (r.position() + static_cast<std::size_t>(bytesPerCell) <= r.size()) v.push_back(bytesPerCell == 2 ? r.u16() : r.u8());
  return v;
}

void mergeCells(std::vector<std::uint32_t>& cells, const std::vector<std::uint32_t>& half, bool high) {
  if (cells.size() < half.size()) cells.resize(half.size(), 0x010020u);
  for (std::size_t i = 0; i < half.size(); ++i)
    cells[i] = high ? ((cells[i] & 0xFFFF) | (half[i] << 16)) : ((cells[i] & 0xFFFF0000u) | half[i]);
}
}  // namespace

TextCharMode charModeForTextMode(TextMode m) {
  switch (m) {
    case TextMode::C64Hires:
      return TextCharMode::Hires;
    case TextMode::C64Multicolor:
    case TextMode::Mega65_80x25Multicolor:
    case TextMode::Mega65_40x25Multicolor:
      return TextCharMode::Multicolor;
    case TextMode::C64ECM:
      return TextCharMode::ECM;
    case TextMode::Mega65_80x25Hires:
    case TextMode::Mega65_40x25Hires:
      return TextCharMode::Mega65Hires;
    case TextMode::Mega65_80x25ECM:
    case TextMode::Mega65_40x25ECM:
      return TextCharMode::Mega65ECM;
    case TextMode::Mega65_40x25FCM:
    case TextMode::Mega65_80x25FCM:
      return TextCharMode::Mega65FCM;
    case TextMode::Mega65_40x25FCM16Bit:
    case TextMode::Mega65_80x25FCM16Bit:
      return TextCharMode::Mega65FCM16Bit;
    case TextMode::Mega65_40x25NCM:
    case TextMode::Mega65_80x25NCM:
      return TextCharMode::Mega65NCM;
    case TextMode::VIC20_8x8:
      return TextCharMode::VIC20;
    case TextMode::VIC20_8x16:
      return TextCharMode::VIC20_8x16;
    case TextMode::X16_80x60:
    case TextMode::X16_80x30:
    case TextMode::X16_40x60:
    case TextMode::X16_40x30:
    case TextMode::X16_40x15:
    case TextMode::X16_20x30:
    case TextMode::X16_20x15:
      return TextCharMode::X16Hires;
    case TextMode::C128VDC_80x25:
      return TextCharMode::C128VDCHires;
    case TextMode::NES:
      return TextCharMode::NES;
    case TextMode::TEDHires:
      return TextCharMode::TEDHires;
    case TextMode::TEDMulticolor:
      return TextCharMode::TEDMulticolor;
    case TextMode::TEDECM:
      return TextCharMode::TEDECM;
    case TextMode::CBM7x0_80x25:
      return TextCharMode::CBM7x0;
    default:
      return TextCharMode::Hires;
  }
}

const char* textModeName(TextMode m) {
  switch (m) {
    case TextMode::C64Hires:
      return "C64 hires";
    case TextMode::C64Multicolor:
      return "C64 multicolor";
    case TextMode::C64ECM:
      return "C64 ECM";
    case TextMode::Mega65_80x25Hires:
      return "MEGA65 80x25 hires";
    case TextMode::Mega65_80x25Multicolor:
      return "MEGA65 80x25 multicolor";
    case TextMode::Mega65_80x25ECM:
      return "MEGA65 80x25 ECM";
    case TextMode::Mega65_40x25FCM:
      return "MEGA65 40x25 full color";
    case TextMode::Mega65_40x25FCM16Bit:
      return "MEGA65 40x25 full color 16-bit";
    case TextMode::Mega65_80x25FCM:
      return "MEGA65 80x25 full color";
    case TextMode::Mega65_80x25FCM16Bit:
      return "MEGA65 80x25 full color 16-bit";
    case TextMode::VIC20_8x8:
      return "VIC-20 8x8";
    case TextMode::Mega65_40x25ECM:
      return "MEGA65 40x25 ECM";
    case TextMode::Mega65_40x25Hires:
      return "MEGA65 40x25 hires";
    case TextMode::Mega65_40x25Multicolor:
      return "MEGA65 40x25 multicolor";
    case TextMode::Mega65_40x25NCM:
      return "MEGA65 40x25 nibble color";
    case TextMode::Mega65_80x25NCM:
      return "MEGA65 80x25 nibble color";
    case TextMode::X16_80x60:
      return "Commander X16 80x60";
    case TextMode::X16_80x30:
      return "Commander X16 80x30";
    case TextMode::X16_40x60:
      return "Commander X16 40x60";
    case TextMode::X16_40x30:
      return "Commander X16 40x30";
    case TextMode::X16_40x15:
      return "Commander X16 40x15";
    case TextMode::X16_20x30:
      return "Commander X16 20x30";
    case TextMode::X16_20x15:
      return "Commander X16 20x15";
    case TextMode::C128VDC_80x25:
      return "C128 VDC 80x25";
    case TextMode::NES:
      return "NES";
    case TextMode::VIC20_8x16:
      return "VIC-20 8x16";
    case TextMode::TEDHires:
      return "TED hires";
    case TextMode::TEDMulticolor:
      return "TED multicolor";
    case TextMode::TEDECM:
      return "TED ECM";
    case TextMode::CBM7x0_80x25:
      return "CBM-II 7x0 80x25";
    default:
      return "unknown";
  }
}

int textModeColumns(TextMode m) {
  switch (m) {
    case TextMode::VIC20_8x8:
    case TextMode::VIC20_8x16:
      return 22;
    case TextMode::Mega65_80x25Hires:
    case TextMode::Mega65_80x25Multicolor:
    case TextMode::Mega65_80x25ECM:
    case TextMode::Mega65_80x25FCM:
    case TextMode::Mega65_80x25FCM16Bit:
    case TextMode::Mega65_80x25NCM:
    case TextMode::X16_80x60:
    case TextMode::X16_80x30:
    case TextMode::C128VDC_80x25:
    case TextMode::CBM7x0_80x25:
      return 80;
    case TextMode::X16_20x30:
    case TextMode::X16_20x15:
      return 20;
    case TextMode::NES:
      return 32;
    default:
      return 40;
  }
}

int textModeRows(TextMode m) {
  switch (m) {
    case TextMode::VIC20_8x8:
      return 23;
    case TextMode::VIC20_8x16:
      return 11;
    case TextMode::X16_80x60:
    case TextMode::X16_40x60:
      return 60;
    case TextMode::X16_80x30:
    case TextMode::X16_40x30:
    case TextMode::X16_20x30:
      return 30;
    case TextMode::X16_40x15:
    case TextMode::X16_20x15:
      return 15;
    case TextMode::NES:
      return 30;
    default:
      return 25;
  }
}

int bytesPerScreenCell(TextMode mode) {
  switch (mode) {
    case TextMode::Mega65_40x25FCM16Bit:
    case TextMode::Mega65_80x25FCM16Bit:
    case TextMode::Mega65_40x25NCM:
    case TextMode::Mega65_80x25NCM:
      return 2;
    default:
      return 1;
  }
}

std::optional<CharScreenProject> CharScreenProject::parse(const Bytes& file, std::string* error) {
  CharScreenProject p;
  p.screens.clear();
  ByteReader in(file);
  bool sawInfo = false;

  while (auto chunk = readChunk(in)) {
    ByteReader r(chunk->data);
    switch (chunk->type) {
      case sid::ProjectInfo: {
        sawInfo = true;
        const std::int32_t version = r.i32();
        const std::int32_t w = r.i32(), h = r.i32();
        p.externalCharset = r.str();
        p.mode = static_cast<TextMode>(r.i32());
        p.screenOffsetX = r.i32();
        p.screenOffsetY = r.i32();
        p.charOffset = r.i32();
        if (version == 0) {   // single screen stored at top level
          CharScreen s;
          s.mode = p.mode;
          s.width = w;
          s.height = h;
          s.cells.assign(static_cast<std::size_t>(std::max(0, w * h)), 0x010020u);
          p.screens.push_back(std::move(s));
        }
        break;
      }
      case sid::MulticolorData:
        p.mode = static_cast<TextMode>(r.u8());
        p.background = r.u8();
        p.multicolor1 = r.u8();
        p.multicolor2 = r.u8();
        break;
      case sid::CharData:
      case sid::ColorData:
        if (p.screens.empty()) break;
        mergeCells(p.screens[0].cells, readCellHalves(r, bytesPerScreenCell(p.mode)), chunk->type == sid::ColorData);
        break;
      case sid::CharsetData: {
        std::string err;
        auto cs = CharsetProject::parse(chunk->data, &err);
        if (!cs) {
          if (error) *error = "Embedded charset: " + err;
          return std::nullopt;
        }
        p.charset = std::move(*cs);
        break;
      }
      case sid::Screen: {
        CharScreen s;
        s.cells.clear();
        while (auto sub = readChunk(r)) {
          ByteReader sr(sub->data);
          switch (sub->type) {
            case sid::ScreenInfo:
              s.name = sr.str();
              s.width = sr.i32();
              s.height = sr.i32();
              s.mode = static_cast<TextMode>(sr.i32());
              break;
            case sid::CharData:
            case sid::ColorData:
              mergeCells(s.cells, readCellHalves(sr, bytesPerScreenCell(s.mode)), sub->type == sid::ColorData);
              break;
            default:
              break;
          }
        }
        p.screens.push_back(std::move(s));
        break;
      }
      default:
        break;
    }
  }
  if (!sawInfo) {
    if (error) *error = "Not a character screen project";
    return std::nullopt;
  }
  if (p.screens.empty()) p.screens.emplace_back();
  return p;
}

Bytes CharScreenProject::serialize() const {
  ByteWriter out;
  {
    ByteWriter w;
    w.i32(1);
    w.i32(0);
    w.i32(0);
    w.str("");
    w.i32(static_cast<std::int32_t>(mode));
    w.i32(screenOffsetX);
    w.i32(screenOffsetY);
    w.i32(charOffset);
    appendChunk(out, sid::ProjectInfo, w.data());
  }
  appendChunk(out, sid::CharsetData, charset.serialize());
  {
    ByteWriter w;
    w.u8(static_cast<std::uint8_t>(mode));
    w.u8(static_cast<std::uint8_t>(background));
    w.u8(static_cast<std::uint8_t>(multicolor1));
    w.u8(static_cast<std::uint8_t>(multicolor2));
    appendChunk(out, sid::MulticolorData, w.data());
  }
  for (const auto& s : screens) {
    ByteWriter sw;
    {
      ByteWriter w;
      w.str(s.name);
      w.i32(s.width);
      w.i32(s.height);
      w.i32(static_cast<std::int32_t>(s.mode));
      appendChunk(sw, sid::ScreenInfo, w.data());
    }
    const bool wide = bytesPerScreenCell(s.mode) == 2;
    for (int half = 0; half < 2; ++half) {
      ByteWriter w;
      for (auto c : s.cells) {
        const std::uint32_t v = half == 0 ? (c & 0xFFFF) : (c >> 16);
        if (wide) w.u16(static_cast<std::uint16_t>(v));
        else w.u8(static_cast<std::uint8_t>(v));
      }
      appendChunk(sw, half == 0 ? sid::CharData : sid::ColorData, w.data());
    }
    appendChunk(out, sid::Screen, sw.data());
  }
  return out.take();
}

Bytes CharScreenProject::screenData(std::size_t index) const {
  Bytes out;
  if (index >= screens.size()) return out;
  const auto& s = screens[index];
  const bool wide = bytesPerScreenCell(s.mode) == 2;
  for (auto c : s.cells) {
    const std::uint32_t v = (c & 0xFFFF) + static_cast<std::uint32_t>(charOffset);
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    if (wide) out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
  }
  return out;
}

Bytes CharScreenProject::colorData(std::size_t index) const {
  Bytes out;
  if (index >= screens.size()) return out;
  for (auto c : screens[index].cells) out.push_back(static_cast<std::uint8_t>((c >> 16) & 0xFF));
  return out;
}

}  // namespace c64

// ======================================================================= maps

namespace c64 {
namespace {
namespace mid {
constexpr std::uint16_t ProjectInfo = 0x1320;
constexpr std::uint16_t ProjectData = 0x1321;
constexpr std::uint16_t Tile = 0x1322;
constexpr std::uint16_t Map = 0x1324;
constexpr std::uint16_t MapInfo = 0x1325;
constexpr std::uint16_t MapData = 0x1326;
constexpr std::uint16_t MapExtraData = 0x1327;
constexpr std::uint16_t MapCharset = 0x1328;
constexpr std::uint16_t MapExtraDataText = 0x1329;
constexpr std::uint16_t MulticolorData = 0x1500;
}  // namespace mid
}  // namespace

std::optional<MapProject> MapProject::parse(const Bytes& file, std::string* error) {
  MapProject p;
  ByteReader in(file);
  bool sawInfo = false;
  while (auto chunk = readChunk(in)) {
    ByteReader r(chunk->data);
    switch (chunk->type) {
      case mid::ProjectInfo:
        sawInfo = true;
        r.u32();   // version
        p.externalCharset = r.str();
        p.showGrid = r.i32() == 1;
        break;
      case mid::MapCharset: {
        std::string err;
        auto cs = CharsetProject::parse(chunk->data, &err);
        if (!cs) {
          if (error) *error = "Embedded charset: " + err;
          return std::nullopt;
        }
        p.charset = std::move(*cs);
        break;
      }
      case mid::ProjectData:
        while (auto sub = readChunk(r)) {
          ByteReader sr(sub->data);
          switch (sub->type) {
            case mid::MulticolorData:
              p.mode = static_cast<TextMode>(sr.u8());
              p.background = sr.u8();
              p.multicolor1 = sr.u8();
              p.multicolor2 = sr.u8();
              p.bgColor4 = sr.u8();
              break;
            case mid::Tile: {
              MapTile t;
              t.name = sr.str();
              t.width = std::max(0, sr.i32());
              t.height = std::max(0, sr.i32());
              for (std::int32_t i = 0; i < t.width * t.height; ++i) {
                MapTileChar c;
                c.character = sr.u8();
                c.color = sr.u8();
                t.chars.push_back(c);
              }
              p.tiles.push_back(std::move(t));
              break;
            }
            case mid::Map: {
              TileMap m;
              while (auto mc = readChunk(sr)) {
                ByteReader mr(mc->data);
                switch (mc->type) {
                  case mid::MapInfo:
                    m.name = mr.str();
                    m.tileSpacingX = mr.i32();
                    m.tileSpacingY = mr.i32();
                    m.altMulticolor1 = mr.i32() - 1;
                    m.altMulticolor2 = mr.i32() - 1;
                    m.altBackground = mr.i32() - 1;
                    m.altBGColor4 = mr.i32() - 1;
                    m.altMode = mr.i32() - 1;
                    break;
                  case mid::MapData:
                    m.width = std::max(0, mr.i32());
                    m.height = std::max(0, mr.i32());
                    m.tiles.clear();
                    for (std::int32_t i = 0; i < m.width * m.height; ++i) m.tiles.push_back(mr.i32());
                    break;
                  case mid::MapExtraData: {
                    const std::uint32_t n = mr.u32();
                    m.extraDataOld = mr.block(n);
                    break;
                  }
                  case mid::MapExtraDataText:
                    m.extraDataText = mr.str();
                    break;
                  default:
                    break;
                }
              }
              p.maps.push_back(std::move(m));
              break;
            }
            default:
              break;
          }
        }
        break;
      default:
        break;
    }
  }
  if (!sawInfo) {
    if (error) *error = "Not a map project";
    return std::nullopt;
  }
  return p;
}

Bytes MapProject::serialize() const {
  ByteWriter out;
  {
    ByteWriter w;
    w.u32(0);
    w.str(externalCharset);
    w.i32(showGrid ? 1 : 0);
    appendChunk(out, mid::ProjectInfo, w.data());
  }
  appendChunk(out, mid::MapCharset, charset.serialize());

  ByteWriter data;
  {
    ByteWriter w;
    w.u8(static_cast<std::uint8_t>(mode));
    w.u8(static_cast<std::uint8_t>(background));
    w.u8(static_cast<std::uint8_t>(multicolor1));
    w.u8(static_cast<std::uint8_t>(multicolor2));
    w.u8(static_cast<std::uint8_t>(bgColor4));
    appendChunk(data, mid::MulticolorData, w.data());
  }
  for (const auto& t : tiles) {
    ByteWriter w;
    w.str(t.name);
    w.i32(t.width);
    w.i32(t.height);
    for (const auto& c : t.chars) {
      w.u8(c.character);
      w.u8(c.color);
    }
    appendChunk(data, mid::Tile, w.data());
  }
  for (const auto& m : maps) {
    ByteWriter mw;
    {
      ByteWriter w;
      w.str(m.name);
      w.i32(m.tileSpacingX);
      w.i32(m.tileSpacingY);
      w.i32(m.altMulticolor1 + 1);
      w.i32(m.altMulticolor2 + 1);
      w.i32(m.altBackground + 1);
      w.i32(m.altBGColor4 + 1);
      w.i32(m.altMode + 1);
      appendChunk(mw, mid::MapInfo, w.data());
    }
    {
      ByteWriter w;
      w.i32(m.width);
      w.i32(m.height);
      for (auto t : m.tiles) w.i32(t);
      appendChunk(mw, mid::MapData, w.data());
    }
    if (!m.extraDataText.empty()) {
      ByteWriter w;
      w.str(m.extraDataText);
      appendChunk(mw, mid::MapExtraDataText, w.data());
    }
    if (!m.extraDataOld.empty()) {
      ByteWriter w;
      w.u32(static_cast<std::uint32_t>(m.extraDataOld.size()));
      w.bytes(m.extraDataOld);
      appendChunk(mw, mid::MapExtraData, w.data());
    }
    appendChunk(data, mid::Map, mw.data());
  }
  appendChunk(out, mid::ProjectData, data.data());
  return out.take();
}

Bytes MapProject::mapData(std::size_t index, bool rowByRow) const {
  Bytes out;
  if (index >= maps.size()) return out;
  const auto& m = maps[index];
  if (static_cast<std::size_t>(m.width) * static_cast<std::size_t>(m.height) != m.tiles.size()) return out;
  if (rowByRow) {
    for (auto t : m.tiles) out.push_back(static_cast<std::uint8_t>(t));
  } else {
    for (std::int32_t x = 0; x < m.width; ++x)
      for (std::int32_t y = 0; y < m.height; ++y)
        out.push_back(static_cast<std::uint8_t>(m.tiles[static_cast<std::size_t>(y * m.width + x)]));
  }
  return out;
}

Bytes MapProject::tileData() const {
  Bytes out;
  std::int32_t tw = 1, th = 1;
  for (const auto& t : tiles) {
    tw = std::max(tw, t.width);
    th = std::max(th, t.height);
  }
  for (std::int32_t y = 0; y < th; ++y)
    for (std::int32_t x = 0; x < tw; ++x)
      for (const auto& t : tiles) {
        const bool inside = x < t.width && y < t.height;
        const MapTileChar c = inside ? t.chars[static_cast<std::size_t>(y * t.width + x)] : MapTileChar{0, 0};
        out.push_back(c.character);
        out.push_back(c.color);
      }
  return out;
}

}  // namespace c64
