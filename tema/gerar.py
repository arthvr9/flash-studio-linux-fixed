#!/usr/bin/env python3
"""Lê os símbolos do executável e gera enderecos.h para o tema."""
import re, subprocess, sys
exe, out = sys.argv[1:3]
want = {
 "WIN_SETBG":"wxWindow::SetBackgroundColour(wxColour const&)",
 "WIN_SETFG":"wxWindow::SetForegroundColour(wxColour const&)",
 "DC_BRUSH":"wxGCDCImpl::SetBrush(wxBrush const&)",
 "DC_PEN":"wxGCDCImpl::SetPen(wxPen const&)",
 "DC_BG":"wxGCDCImpl::SetBackground(wxBrush const&)",
 "DC_TEXT":"wxGCDCImpl::SetTextForeground(wxColour const&)",
 "NSVG":"nsvgParse",
 "IM_U32":"ImGui::PushStyleColor(int, unsigned int)",
 "IM_VEC":"ImGui::PushStyleColor(int, ImVec4 const&)",
 "COL_INIT":"wxColour::InitRGBA(unsigned char, unsigned char, unsigned char, unsigned char)",
 "COL_R":"wxColour::Red() const","COL_G":"wxColour::Green() const",
 "COL_B":"wxColour::Blue() const","COL_A":"wxColour::Alpha() const",
 "COL_VT":"vtable for wxColour",
 "OBJ_REF":"wxObject::Ref(wxObject const&)","OBJ_UNREF":"wxObject::UnRef()",
 "BR_GET":"wxBrush::GetColour() const","BR_STYLE":"wxBrush::GetStyle() const",
 "BR_SET":"wxBrush::SetColour(wxColour const&)","BR_VT":"vtable for wxBrush",
 "PEN_GET":"wxPen::GetColour() const","PEN_STYLE":"wxPen::GetStyle() const",
 "PEN_SET":"wxPen::SetColour(wxColour const&)","PEN_VT":"vtable for wxPen",
 "IM_RECT":"ImDrawList::AddRectFilled(ImVec2 const&, ImVec2 const&, unsigned int, float, int)",
 "IM_CIRC":"ImDrawList::AddCircleFilled(ImVec2 const&, float, unsigned int, int)",
 "IMG_LOAD":"wxImage::LoadFile(wxString const&, wxBitmapType, int)",
 "IMG_DATA":"wxImage::GetData() const","IMG_W":"wxImage::GetWidth() const","IMG_H":"wxImage::GetHeight() const",
 "BG3D":"DEFAULT_BG_LIGHT_COLOR_DARK",
}
im = "ORCA HOVER ACTIVE BUTTON_BACKGROUND BUTTON_HOVERED BUTTON_ACTIVE WINDOW_BACKGROUND BLUE_LIGHT GREEN_LIGHT TITLE_BG TOOLBAR_BG_DARK WINDOW_BG_DARK SEPARATOR_DARK".split()
# quem desenha cor de filamento fica de fora, para a cor mostrada ser a real
keep = re.compile(r"filament|\bams|::ams|extruder|colou?rpick|flushvol|wiping|swatch|matl|materialslot|slotcolor|spool", re.I)
sym, skip = {}, []
for l in subprocess.run(["nm","-SC",exe],capture_output=True,text=True,check=True).stdout.splitlines():
    m = re.match(r"([0-9a-f]+) (?:([0-9a-f]+) )?(\w) (.*)", l)
    if not m: continue
    a, n, k, name = int(m[1],16), int(m[2] or "0",16), m[3], m[4]
    sym.setdefault(name, a)
    if k in "tTwW" and n and keep.search(name.split("(")[0]): skip.append((a, a+n))
bid = re.search(r"Build ID: (\w+)", subprocess.run(["readelf","-n",exe],capture_output=True,text=True).stdout)[1]
# os desvios em tema.c foram conferidos byte a byte só nesta versão (1.7.8)
if bid != "d8ad4b5b597d7d29e13382ff8db8089b61d86589": sys.exit("O tema só funciona com o Flash Studio 1.7.8 (Ubuntu 24.04).")
falta = [v for v in want.values() if v not in sym]
if falta: sys.exit("Versão incompatível, faltam: " + ", ".join(falta))
m = []
for a,b in sorted(set(skip)):
    if m and a <= m[-1][1]+16: m[-1][1] = max(b, m[-1][1])
    else: m.append([a,b])
with open(out,"w") as f:
    f.write(f'#define BUILD_ID "{bid}"\n')
    for k,v in want.items(): f.write(f"#define A_{k} 0x{sym[v]:x}UL\n")
    f.write("static const unsigned long IM_COLS[]={%s};\n" % ",".join(hex(sym["Slic3r::GUI::ImGuiWrapper::COL_"+c]) for c in im))
    f.write("static const unsigned long SKIP[][2]={%s};\n" % ",".join("{%#x,%#x}"%tuple(x) for x in m))
print(f"{len(want)} funções, {len(m)} trechos de filamento preservados")
