# TIMELESS (NINE HANDS | DSP) - notice PDF en français, illustrée avec le rendu réel du plugin (tools/render).
# Usage : python3 tools/manual.py <dossier des captures (sortie de tools/render)> <fichier PDF de sortie>
import os, sys, re, subprocess
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, NextPageTemplate, Frame, Paragraph, Spacer, Image as RLImage,
                                Table, TableStyle, PageBreak, KeepTogether, CondPageBreak)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHOTS = sys.argv[1]
OUT = sys.argv[2]
VERSION = re.search(r"project\(Timeless VERSION ([0-9.]+)\)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
TMP = os.path.join(os.path.dirname(os.path.abspath(OUT)), "notice_tmp")
os.makedirs(TMP, exist_ok=True)

FONTS = os.path.join(ROOT, "fonts"); FONTS2 = os.path.join(ROOT, "tools", "fonts_notice")
for n, f, d in (("Pop", "Poppins-Regular", FONTS), ("PopL", "Poppins-Light", FONTS2), ("PopM", "Poppins-Medium", FONTS), ("PopB", "Poppins-Bold", FONTS),
                ("Title", "BarlowCondensed-ExtraBold", FONTS2)):
    pdfmetrics.registerFont(TTFont(n, os.path.join(d, f + ".ttf")))

ACC = colors.HexColor("#D9822B"); ACC_L = colors.HexColor("#FFA040")        # ambre d'accent de Timeless (thème Graphite)
DARK = colors.HexColor("#1A1C22"); GREY = colors.HexColor("#646B76"); LIGHT = colors.HexColor("#FDF1E4")
LOGO_PNG = os.path.join(TMP, "nine_hands_logo_blanc.png")
subprocess.run(["rsvg-convert", "-w", "1200", os.path.join(ROOT, "logo", "NineHandsLogoWhite.svg"), "-o", LOGO_PNG], check=True)

def shot(name): return Image.open(os.path.join(SHOTS, name)).convert("RGB")
src = shot("timeless_space_tape.png")
k = src.width / 960.0                                  # repère de l'interface : 960 x 540 unités (taille 60 %)

# ---------- capture annotée ----------
marks = [(1, 352, 23), (2, 742, 23), (3, 917, 41), (4, 18, 60), (5, 400, 62), (6, 610, 66), (7, 630, 88), (8, 226, 120), (9, 226, 284),
         (10, 486, 284), (11, 776, 64), (12, 838, 70), (13, 838, 128), (14, 838, 206), (15, 838, 322), (16, 40, 400), (17, 186, 397),
         (18, 190, 432), (19, 812, 405), (20, 771, 486)]
ann = src.copy(); dr = ImageDraw.Draw(ann)
fnt = ImageFont.truetype(os.path.join(FONTS, "Poppins-Bold.ttf"), 22)
for n, x, y in marks:
    cx, cy, r = x * k, y * k, 17
    dr.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 255, 255), outline=(217, 130, 43), width=4)
    dr.text((cx, cy + 1), str(n), font=fnt, fill=(120, 60, 10), anchor="mm")
annotated = os.path.join(TMP, "annotated.png"); ann.save(annotated)

def crop_u(im, box): return im.crop(tuple(int(v * k) for v in box))
bars = os.path.join(TMP, "bars.png")
a = crop_u(src, (350, 6, 610, 40)); b = crop_u(shot("timeless_status.png"), (350, 6, 610, 40))
st_img = Image.new("RGB", (a.width, a.height * 2 + 12), (255, 255, 255)); st_img.paste(a, (0, 0)); st_img.paste(b, (0, a.height + 12)); st_img.save(bars)
machp = os.path.join(TMP, "machines.png"); crop_u(src, (10, 47, 198, 357)).save(machp)
drump = os.path.join(TMP, "drum.png"); crop_u(shot("timeless_drum_echo.png"), (206, 47, 760, 357)).save(drump)
pingp = os.path.join(TMP, "ping.png"); crop_u(shot("timeless_ping_pong.png"), (206, 47, 760, 357)).save(pingp)
meters = os.path.join(TMP, "meters.png"); crop_u(src, (768, 47, 950, 357)).save(meters)
outp = os.path.join(TMP, "out.png"); crop_u(src, (768, 365, 950, 530)).save(outp)
echop = os.path.join(TMP, "echo.png"); crop_u(src, (183, 365, 760, 530)).save(echop)

# ---------- couverture : fenêtre détourée (coins arrondis) sur fond noir, reflet au sol, halo ambre très doux ----------
cutw, cuth = src.size
rmask = Image.new("L", src.size, 0); ImageDraw.Draw(rmask).rounded_rectangle((0, 0, cutw - 1, cuth - 1), radius=int(16 * k), fill=255)
cut = Image.new("RGBA", src.size, (0, 0, 0, 0)); cut.paste(src, (0, 0), rmask)
cw, ch = cut.size
pad = int(cw * 0.10)
canvas = Image.new("RGBA", (cw + 2 * pad, int(ch * 1.30) + pad), (0, 0, 0, 255))
yy, xx = np.mgrid[0:canvas.height, 0:canvas.width].astype(np.float64)
gcx, gcy = canvas.width / 2, pad + ch * 0.45
glow = np.exp(-(((xx - gcx) / (cw * 0.52)) ** 2 + ((yy - gcy) / (ch * 0.48)) ** 2)) * 34
edge = np.clip(np.minimum.reduce([xx, canvas.width - 1 - xx, yy, canvas.height - 1 - yy]) / (pad * 0.9), 0, 1)
glow *= edge ** 2
halo = np.dstack([glow * 1.0, glow * 0.63, glow * 0.25, np.full_like(glow, 255)]).astype(np.uint8)
canvas = Image.alpha_composite(canvas, Image.fromarray(halo, "RGBA"))
refl = cut.transpose(Image.FLIP_TOP_BOTTOM)
ra = np.array(refl).astype(np.float64)
fade = np.clip(1 - np.arange(refl.height) / (refl.height * 0.22), 0, 1) ** 1.6 * 0.22
ra[..., 3] *= fade[:, None]
canvas.alpha_composite(Image.fromarray(ra.astype(np.uint8), "RGBA"), (pad, pad + ch + 6))
canvas.alpha_composite(cut, (pad, pad))
canvas = canvas.crop((0, 0, canvas.width, pad + int(ch * 1.20)))
cover = os.path.join(TMP, "cover_cutout.png"); canvas.convert("RGB").save(cover)
COVER_PAD, COVER_CW, COVER_CH = pad, cw, ch

def img(path, width):
    im = Image.open(path); h = width * im.height / im.width
    return RLImage(path, width=width, height=h)

st = {
    "h1": ParagraphStyle("h1", fontName="PopB", fontSize=20, leading=24, textColor=ACC, spaceAfter=8, spaceBefore=4, keepWithNext=1),
    "h2": ParagraphStyle("h2", fontName="PopM", fontSize=13, leading=17, textColor=DARK, spaceAfter=4, spaceBefore=10, keepWithNext=1),
    "p": ParagraphStyle("p", fontName="Pop", fontSize=9.6, leading=14, textColor=DARK, spaceAfter=5),
    "small": ParagraphStyle("small", fontName="Pop", fontSize=8.2, leading=11.5, textColor=GREY, spaceAfter=6),
    "cell": ParagraphStyle("cell", fontName="Pop", fontSize=8.4, leading=11, textColor=DARK),
    "cellb": ParagraphStyle("cellb", fontName="PopM", fontSize=8.4, leading=11, textColor=DARK),
}
def P(t, s="p"): return Paragraph(t, st[s])
def bullets(items): return [P("&bull;&nbsp;&nbsp;" + i) for i in items]
def table(rows, widths, header=True):
    data = [[P(c, "cellb" if (header and r == 0) else "cell") for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.3, colors.HexColor("#EADFD2")),
             ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3)]
    if header: style += [("BACKGROUND", (0, 0), (-1, 0), LIGHT), ("LINEBELOW", (0, 0), (-1, 0), 0.8, ACC)]
    t.setStyle(TableStyle(style)); return t
def side(text_items, image, iw):
    t = Table([[text_items, [img(image, iw)]]], colWidths=[W - iw - 4 * mm, iw + 4 * mm])
    t.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)])); return t

W = A4[0] - 36 * mm
f = [NextPageTemplate("p"), Spacer(1, 1), PageBreak()]

# ---------- 1. Présentation ----------
f.append(P("1. Présentation", "h1"))
f += [P("<b>Timeless</b> réunit dans un seul rack les douze delays qui ont fait l'histoire de l'écho : les machines à bande et le tambour magnétique des années 60-70, les grandes pédales analogiques à puces BBD, la pédale numérique de scène, et les racks numériques qu'on trouvait dans toutes les cabines des grands studios."),
      P("Chaque machine est reproduite dans son son <b>et</b> dans sa façon de réagir : têtes de lecture réelles, vitesse de bande qui glisse quand on change le temps, bande passante des BBD qui baisse quand l'écho s'allonge, compander qui « respire », convertisseurs 12 bits d'époque, ducking du TC 2290… Toutes partagent les mêmes commandes, si bien qu'on passe de l'une à l'autre en gardant ses réglages : les répétitions déjà lancées continuent avec le caractère de la nouvelle machine."),
      P("Les noms des machines sont propres à Timeless ; l'appareil d'origine est rappelé sous le nom, à l'écran. Timeless n'est affilié à aucun de ces fabricants.", "small")]

# ---------- 2. Installation ----------
f.append(P("2. Installation", "h1"))
f.append(P("Windows", "h2"))
f.append(P("Téléchargez <b>Timeless-VST3-Windows.zip</b>, décompressez-le et copiez le dossier <b>Timeless.vst3</b> dans <b>C:\\Program Files\\Common Files\\VST3</b>."))
f.append(P("macOS", "h2"))
f.append(P("Téléchargez <b>Timeless-VST3-macOS.zip</b>, décompressez-le et copiez <b>Timeless.vst3</b> dans <b>~/Library/Audio/Plug-Ins/VST3</b> (binaire universel Apple Silicon et Intel). Le plugin est signé ad hoc : au premier lancement, autorisez-le si besoin dans Réglages Système &gt; Confidentialité et sécurité."))
f.append(P("Dans Reaper", "h2"))
f.append(P("Options &gt; Preferences &gt; Plug-ins &gt; VST : <b>Re-scan</b>. Timeless apparaît sous le nom <b>Timeless (NINE HANDS | DSP)</b>. Il accepte une piste mono ou stéréo et n'ajoute <b>aucune latence</b>."))
f.append(PageBreak())

# ---------- 3. Vue d'ensemble ----------
f.append(P("3. Vue d'ensemble", "h1"))
f.append(img(annotated, W)); f.append(Spacer(1, 3 * mm))
ov = [["N°", "Élément", "Rôle"],
      ["1", "Barre de presets", "Flèches : preset précédent / suivant ; clic sur le nom : liste. Devient la ligne d'état pendant un réglage."],
      ["2", "Tempo", "Tempo de l'hôte ; SYNC et la valeur de note quand la synchro est active, sinon ZERO LATENCY."],
      ["3", "Power", "Allume ou contourne Timeless, en fondu (avec TRAILS, les répétitions finissent de s'éteindre)."],
      ["4", "MACHINES", "Les 12 machines en 4 familles. Clic : changement de machine (fondu de 12 ms)."],
      ["5", "Fiche de la machine", "Nom, appareil d'origine et année, caractère."],
      ["6", "Étiquette technique", "Technologie modélisée (bande, BBD, convertisseurs…)."],
      ["7", "PLAYBACK HEADS", "Têtes de lecture (Space Tape : 3, Drum Echo : 4), à combiner librement."],
      ["8", "ECHO MAP", "Carte des échos : chaque répétition à son temps et à son niveau réels (section 7)."],
      ["9", "REPEAT TONE", "Réponse en fréquence de la 1re, 2e et 4e répétition."],
      ["10", "ECHO &amp; MOTION", "Niveau de l'écho et mouvement (wow, flutter, LFO) en direct."],
      ["11", "IN / WET / OUT", "Crêtes de l'entrée, de l'écho seul et de la sortie."],
      ["12", "TIME", "Temps réel de l'écho ; repère qui clignote au rythme de l'écho. Clic : menu de synchro."],
      ["13", "REPEATS, DECAY, BANDWIDTH", "Nombre de répétitions audibles, temps de déclin à −60 dB, bande passante actuelle."],
      ["14", "DUCKING", "Atténuation de l'écho par le DUCK, en direct."],
      ["15", "TAP", "Tap tempo : tapez au moins deux fois."],
      ["16", "DRIVE", "Niveau d'entrée dans la machine (préampli, saturation)."],
      ["17", "Modes stéréo", "Mono, Stereo, Ping-Pong, Wide ; description à droite."],
      ["18", "Réglages de l'écho", "TIME, FEEDBACK, LOW CUT, HIGH CUT, WOW / MOD, RATE, AGE, DUCK (section 5)."],
      ["19", "MIX", "Mélange entre le son direct et l'écho."],
      ["20", "Boutons de sortie", "SYNC, NOTE, FREEZE, TRAILS, KILL DRY, FB INV (section 6)."]]
f.append(table(ov, [9 * mm, 40 * mm, W - 49 * mm]))
f.append(PageBreak())

# ---------- 4. Les machines ----------
f.append(P("4. Les douze machines", "h1"))
f.append(side([P("La liste de gauche range les machines par famille. Un clic change de machine ; clic droit : même liste avec le nom de l'appareil d'origine, et MIDI Learn du choix de machine (pratique avec une pédale à boutons)."),
               P("Les réglages restent en place quand on change de machine, et les répétitions déjà dans la mémoire continuent avec le caractère de la nouvelle : on peut passer d'une bande à un rack en plein morceau.")], machp, 48 * mm))
f.append(P("Bande et tambour magnétique", "h2"))
f.append(table([["Machine", "D'après", "Ce qui est modélisé"],
                ["Space Tape", "Roland RE-201 Space Echo (1974)", "3 têtes de lecture (1/3, 2/3 et la totalité du temps réglé), combinables ; glissé de vitesse de bande ; wow à 0,55 Hz et flutter à 6,8 Hz ; bosse de tête à 110 Hz (+2,5 dB) ; bande passante 5,8 kHz ; saturation asymétrique de la bande qui fait monter l'auto-oscillation ; souffle."],
                ["Plex Tape", "Maestro Echoplex EP-3 (1970)", "Une tête ; préampli FET (présence +2 dB à 3,2 kHz, légère saturation) qui donne l'éclat typique, même écho coupé ; bande passante 7,2 kHz ; flutter plus rapide (9,5 Hz)."],
                ["Drum Echo", "Binson Echorec 2 (1961)", "Tambour magnétique à 4 têtes (1/4, 1/2, 3/4 et la totalité du temps : double croche, croche, croche pointée et noire quand le temps vaut une noire) ; préampli à lampe ; échos sombres (4,4 kHz) ; tremblement de rotation du tambour ; toutes les têtes ensemble = effet « Swell »."]],
               [24 * mm, 38 * mm, W - 62 * mm]))
f.append(P("Analogiques à BBD", "h2"))
f.append(table([["Machine", "D'après", "Ce qui est modélisé"],
                ["Memory Lane", "Electro-Harmonix Deluxe Memory Man (1976)", "2 x MN3005 (8 192 étages) : la bande passante suit l'horloge, donc l'écho s'assombrit quand il s'allonge (environ 4,2 kHz à 300 ms, 2,6 kHz à 420 ms) ; compander 2:1 (NE570) à chaque passage, qui fait « respirer » les fins d'échos ; chorus / vibrato triangle jusqu'à 3,2 ms."],
                ["Bucket 300", "Boss DM-2 (1981)", "MN3005 (4 096 étages), bande passante 3,4 kHz au plus, sans compander : répétitions rondes et chaudes, le slapback de référence."],
                ["Green Copy", "MXR Carbon Copy (2008)", "8 192 étages, bande passante 3 kHz au plus, compander, modulation triangle lente (bouton MOD de l'original)."]],
               [24 * mm, 38 * mm, W - 62 * mm]))
f.append(P("Numériques", "h2"))
f.append(table([["Machine", "D'après", "Ce qui est modélisé"],
                ["Compact Digital", "Boss DD-3 (1986)", "Convertisseurs 12 bits sans dither (grain des fins d'échos), bande passante 7 kHz, répétitions nettes et précises."],
                ["Dynamic Digital", "TC Electronic 2290 (1985)", "16 bits, pleine bande (19 kHz), répétitions sans perte ; c'est la machine faite pour le DUCK (« dynamic delay ») ; modulation douce."],
                ["Rack 42", "Lexicon PCM42 (1981)", "12 bits à gain variable (le grain suit le niveau), 11,5 kHz, petite saturation d'entrée ; modulation VCO triangle ; avec FB INV, le célèbre écho inversé."],
                ["British Digital", "AMS DMX 15-80S (1978)", "14 bits, 18 kHz constants quel que soit le temps : écho net, solide, très « studio »."],
                ["Eighties Rack", "Roland SDE-3000 (1983)", "12 bits compandés (gain variable), 17 kHz, préampli légèrement coloré, LFO analogique : le son des solos « wet / dry / wet » des années 80 (mode Wide)."],
                ["Ultra Mod", "Eventide H3000 (1986)", "Chemin numérique transparent, pleine bande, modulation stéréo lente et profonde (gauche et droite en quadrature)."]],
               [24 * mm, 38 * mm, W - 62 * mm]))
f.append(P("Le temps est libre de 1 ms à 2 s sur toutes les machines (les originaux en avaient moins : 300 ms pour le DM-2, 550 ms pour le Memory Man…), pour pouvoir suivre n'importe quel tempo. Sur les BBD, un temps long assombrit l'écho comme le ferait la vraie puce.", "small"))

# ---------- 5. Réglages ----------
f.append(P("5. Les réglages", "h1"))
f.append(img(echop, W)); f.append(Spacer(1, 2 * mm))
f.append(table([["Réglage", "Plage (défaut)", "Rôle"],
                ["DRIVE", "−12 à +24 dB (0 dB)", "Niveau d'entrée dans la machine. Sur les bandes et le tambour, il pousse la saturation (et celle du préampli sur Plex Tape et Drum Echo) ; sur les BBD, il fait travailler le compander et l'écrêtage des puces ; sur les numériques, il approche le plafond des convertisseurs. Le son direct n'est pas touché."],
                ["TIME", "1 à 2 000 ms (375 ms)", "Temps de l'écho. Sur Space Tape et Drum Echo, c'est le temps de la tête la plus éloignée (la vitesse de la bande ou du tambour). Avec SYNC, ce potard choisit la valeur de note."],
                ["FEEDBACK", "0 à 120 % (40 %)", "Nombre de répétitions. Au-delà de 100 %, l'écho s'emballe et auto-oscille ; la saturation de la machine le contient (jamais au-dessus de 0 dBFS)."],
                ["LOW CUT", "OFF (20 Hz) à 1 kHz", "Coupe-bas dans la boucle : chaque répétition perd un peu plus de grave. Idéal pour garder le bas du spectre propre."],
                ["HIGH CUT", "1 kHz à OFF (20 kHz)", "Coupe-haut dans la boucle, en plus de la bande passante propre à la machine : les répétitions s'assombrissent de plus en plus."],
                ["WOW / MOD", "0 à 100 % (50 %)", "Mouvement de la machine. 50 % = la valeur de l'original ; 100 % = deux fois plus. Bandes et tambour : wow et flutter ; BBD et numériques : profondeur du chorus / vibrato."],
                ["RATE", "0,05 à 10 Hz (1 Hz)", "Vitesse du LFO des BBD et des numériques. Sur les bandes et le tambour, accélère ou ralentit le wow et le flutter (de 0,25 à 4 fois la vitesse d'origine)."],
                ["AGE", "0 à 100 % (25 %)", "Usure : souffle, perte d'aigu (jusqu'à −45 % de bande passante sur l'analogique, −25 % sur le numérique), wow et flutter plus marqués, saturation plus forte."],
                ["DUCK", "0 à 100 % (0 %)", "L'écho s'efface quand vous jouez et revient dans les silences (jusqu'à −30 dB). Attaque 4 ms, retour 120 ms."],
                ["MIX", "0 à 100 % (35 %)", "Jusqu'à 50 %, le son direct reste à son niveau et l'écho monte ; au-delà, l'écho est plein et le son direct baisse. 100 % = écho seul."]],
               [22 * mm, 32 * mm, W - 54 * mm]))
f.append(P("Potards : glisser verticalement (Maj : réglage fin), molette, <b>double-clic</b> : valeur par défaut, <b>clic droit</b> : MIDI Learn. La valeur s'affiche dans une pastille au bout de l'anneau lumineux.", "small"))
f.append(P("Têtes de lecture", "h2"))
f.append(img(drump, W))
f.append(P("Drum Echo, têtes 3 et 4 en synchro à la noire : la carte des échos montre le rythme croche pointée + noire qui se construit répétition après répétition.", "small"))
f.append(P("Sur Space Tape (3 têtes) et Drum Echo (4 têtes), les boutons PLAYBACK HEADS de l'écran choisissent les têtes lues. Plusieurs têtes ensemble donnent des rythmes : le signal relu par chaque tête est réinjecté, si bien que les échos se croisent (têtes 2 + 3 du Space Echo : le rythme « dub »). La réinjection est répartie entre les têtes : FEEDBACK garde le même sens quel que soit leur nombre."))

# ---------- 6. Stéréo et sortie ----------
f.append(P("6. Stéréo, synchro et sortie", "h1"))
f.append(table([["Mode", "Fonctionnement"],
                ["Mono", "Les deux canaux sont additionnés : écho identique des deux côtés."],
                ["Stereo", "Chaque côté fait l'écho de sa propre entrée ; la modulation de droite est décalée d'un quart de cycle, ce qui élargit les sons modulés."],
                ["Ping-Pong", "L'écho part à gauche puis rebondit à droite, et ainsi de suite (carte des échos en deux couleurs)."],
                ["Wide", "Le côté droit est 7 % plus long : l'écho s'ouvre en stéréo, comme les deux racks décalés des solos des années 80."]],
               [24 * mm, W - 24 * mm]))
f.append(Spacer(1, 2 * mm))
f.append(side(bullets(["<b>SYNC</b> : cale le temps sur le tempo de l'hôte. Le potard TIME choisit alors la note.",
                       "<b>NOTE</b> : clic pour la liste, de 1/32 à la ronde, avec pointées (D) et triolets (T), et le temps en ms au tempo actuel.",
                       "<b>FREEZE</b> : plus rien n'entre, la boucle tourne sans perte : répétition infinie de ce qui est en mémoire, sur laquelle on joue.",
                       "<b>TRAILS</b> (allumé par défaut) : quand on éteint Timeless, les répétitions s'éteignent naturellement au lieu d'être coupées.",
                       "<b>KILL DRY</b> : écho seul (pour un retour d'effet ou un rig wet / dry / wet).",
                       "<b>FB INV</b> : inverse la polarité de la réinjection (PCM42, SDE-3000) : échos plus creux, auto-oscillation différente.",
                       "<b>TAP</b> (à droite) : tapez le tempo ; la synchro se coupe et le temps prend l'intervalle moyen des derniers coups."]), outp, 56 * mm))
f.append(img(pingp, W))
f.append(P("Mode Ping-Pong (preset Ping-Pong Eighths) : répétitions de gauche en ambre, de droite en bleu.", "small"))

# ---------- 7. Écran et mesures ----------
f.append(P("7. Écran et mesures", "h1"))
f.append(side([P("<b>ECHO MAP</b> : la barre blanche est le son direct ; chaque barre ambre est une répétition, à son temps et à son niveau (de 0 à −54 dB), têtes et réinjection comprises. Plus la répétition est lointaine, plus sa couleur s'assombrit."),
               P("<b>REPEAT TONE</b> : réponse en fréquence de la 1re, 2e et 4e répétition (machine + LOW CUT + HIGH CUT + AGE). On voit tout de suite qu'un écho de BBD s'assombrit quand le temps s'allonge."),
               P("<b>ECHO &amp; MOTION</b> : niveau de l'écho (gris) et mouvement de la machine (ambre) sur les 4 dernières secondes."),
               P("<b>IN / WET / OUT</b> : crêtes de −60 à 0 dB avec maintien de 1,5 s. <b>REPEATS</b> : répétitions au-dessus de −40 dB. <b>DECAY</b> : temps pour descendre à −60 dB (HOLD en FREEZE). <b>BANDWIDTH</b> : bande passante actuelle (pour les BBD, elle dépend de l'horloge). <b>DUCKING</b> : atténuation en cours.")], meters, 50 * mm))

# ---------- 8. MIDI ----------
f.append(P("8. MIDI et automation", "h1"))
f += bullets(["Tous les réglages sont automatisables dans le DAW : Power, Machine, Time, Sync, Note, Feedback, Low Cut, High Cut, Mod, Rate, Age, Duck, Drive, Mix, Stereo Mode, Head 1 à 4, Freeze, Trails, Kill Dry, Feedback Invert.",
              "<b>MIDI Learn</b> : clic droit sur un potard, une machine, un mode stéréo ou un bouton &gt; <b>MIDI Learn</b>, puis bougez la pédale d'expression ou le bouton MIDI. La ligne d'état affiche MIDI LEARN puis le CC appris. <b>Clear MIDI</b> retire l'assignation ; clic droit &gt; MIDI &gt; <b>Clear all MIDI</b> les retire toutes.",
              "Aucun CC n'est assigné par défaut. Les assignations sont sauvegardées avec le projet. La course réelle de la pédale d'expression est apprise (une pédale qui n'envoie que 2 à 116 atteint quand même 0 et 100 %).",
              "Une pédale d'expression sur TIME fait glisser la hauteur des répétitions sur les bandes et les BBD (comme en tournant le vrai bouton), et passe sans clic par un fondu sur les numériques. FREEZE sur un footswitch (M-Vave Chocolate Plus) : idéal pour tenir une nappe."])

# ---------- 9. Fenêtre ----------
f.append(P("9. Fenêtre et ligne d'état", "h1"))
wt = Table([[[P("La fenêtre s'ouvre à la taille par défaut (<b>60 %</b>) et ne peut pas être réduite en dessous. Clic droit &gt; <b>Plugin size</b> : 60 %, 75 % ou 100 % (taille enregistrée avec le projet) ; le coin en bas à droite agrandit jusqu'à 150 % en gardant les proportions. Clic droit &gt; <b>Glow intensity</b> : 25, 50, 75 ou 100 %."),
              P("La <b>barre de presets</b> et la <b>ligne d'état</b> partagent la même pastille : dès qu'un réglage bouge (souris, molette, automation, MIDI, TAP), la ligne d'état prend sa place avec la valeur en direct, puis s'efface 2,5 s après. Un clic sur la pastille fait revenir la barre de presets tout de suite.")],
             [img(bars, 66 * mm), P("Au repos (barre de presets) et pendant un réglage (ligne d'état).", "small")]]], colWidths=[W - 70 * mm, 70 * mm])
wt.setStyle(TableStyle([("VALIGN", (0, 0), (-1, -1), "TOP"), ("LEFTPADDING", (0, 0), (0, 0), 0)]))
f.append(wt)
f.append(P("Clic droit sur le fond : Presets, Machine, Stereo mode, Sync to host tempo, Freeze, Trails when bypassed, Kill dry, Feedback invert, MIDI, Plugin size, Glow intensity.", "small"))

# ---------- 10. Presets ----------
f.append(P("10. Presets", "h1"))
f.append(P("Flèches de la barre de presets, clic sur son nom, clic droit &gt; Presets, ou menu de presets du DAW. Un astérisque signale un preset modifié. <b>Save preset...</b> / <b>Load preset...</b> : fichiers .timeless (dossier Documents/Nine Hands DSP/Timeless). Les presets ne touchent ni à Power, ni à FREEZE, ni à TRAILS ; les réglages non cités reprennent leur valeur par défaut."))
f.append(table([["Preset", "Contenu"],
                ["Default", "Space Tape, tête 3, 375 ms, FEEDBACK 40 %, MIX 35 %."],
                ["Space Tape - Dub Echo", "Têtes 2 + 3, 480 ms, FEEDBACK 72 %, LOW CUT 120 Hz, HIGH CUT 6 kHz, AGE 40 %, WOW 60 %, MIX 45 %."],
                ["Space Tape - Rhythm 1+2+3", "Les 3 têtes, synchro à la noire, FEEDBACK 35 %."],
                ["Space Tape - Runaway", "420 ms, FEEDBACK 108 % (auto-oscillation), AGE 55 %, WOW 70 %, MIX 50 %."],
                ["Plex - Slapback", "110 ms, FEEDBACK 10 %, DRIVE +3 dB, MIX 40 %."],
                ["Plex - Lead Sparkle", "420 ms, FEEDBACK 38 %, DRIVE +4 dB, MIX 30 %."],
                ["Drum Echo - Four Heads", "Têtes 3 + 4, synchro à la noire, FEEDBACK 45 %, MIX 40 %."],
                ["Drum Echo - Swell", "Les 4 têtes, 300 ms, FEEDBACK 70 %, WOW 70 %, MIX 45 %."],
                ["Memory Lane - Chorus Echo", "420 ms, FEEDBACK 45 %, MOD 100 %, RATE 0,8 Hz, MIX 40 %."],
                ["Memory Lane - Vibrato Haze", "60 ms, FEEDBACK 20 %, MOD 100 %, RATE 5,5 Hz, MIX 50 %."],
                ["Bucket 300 - Warm Slap", "120 ms, FEEDBACK 15 %, MIX 40 %."],
                ["Green Copy - Mod Lead", "450 ms, FEEDBACK 40 %, MOD 70 %, RATE 1,2 Hz, MIX 32 %."],
                ["Compact Digital - 80s Lead", "330 ms, FEEDBACK 35 %, sans modulation, MIX 30 %."],
                ["Dynamic Digital - Ducked Lead", "Synchro noire pointée, FEEDBACK 40 %, DUCK 60 %, Wide, MIX 40 %."],
                ["Rack 42 - Vocal Slap", "95 ms, une répétition, LOW CUT 150 Hz, HIGH CUT 9 kHz, MOD 20 %, MIX 30 %."],
                ["British Digital - Vocal Throw", "Synchro croche pointée, FEEDBACK 30 %, DUCK 35 %, LOW CUT 200 Hz, HIGH CUT 7 kHz, MIX 30 %."],
                ["Eighties Rack - Wet / Dry / Wet", "Wide, 420 ms, FEEDBACK 30 %, MOD 40 %, MIX 40 %."],
                ["Ultra Mod - Stereo Wash", "380 ms, FEEDBACK 45 %, MOD 70 %, RATE 0,45 Hz, MIX 35 %."],
                ["Ping-Pong Eighths", "Dynamic Digital, Ping-Pong, synchro à la croche, FEEDBACK 50 %, MIX 35 %."],
                ["Metal Lead 7-String (Ducked)", "Dynamic Digital, synchro noire pointée, FEEDBACK 35 %, DUCK 70 %, LOW CUT 250 Hz, HIGH CUT 6 kHz, Wide, MIX 35 %."]],
               [52 * mm, W - 52 * mm]))

# ---------- 11. Conseils ----------
f.append(P("11. Conseils d'utilisation", "h1"))
f += bullets(["En guitare, Timeless se place <b>après</b> Ampire et Impulse (l'écho d'un ampli, comme en boucle d'effets) pour des répétitions nettes ; <b>avant</b> l'ampli pour le grain des vieilles pédales (Bucket 300, Memory Lane) qui saturent avec lui.",
              "Guitare 7 cordes accordée en G (ou plus bas) : montez LOW CUT vers 200-300 Hz et réglez le DUCK vers 50-70 % : les riffs restent serrés, l'écho n'apparaît que dans les respirations (preset <b>Metal Lead 7-String</b>).",
              "Pour une voix : Rack 42 en slapback (80 à 120 ms, une répétition) ou British Digital en synchro, avec LOW CUT 150-250 Hz et un peu de DUCK.",
              "Dub et sons de cassette : Space Tape, têtes 2 + 3, FEEDBACK 70-110 %, AGE 40-60 %, et un geste sur TIME pour faire plonger la hauteur des répétitions.",
              "Sur une piste d'effet (envoi), allumez KILL DRY."])

# ---------- 12. Caractéristiques ----------
f.append(KeepTogether([P("12. Caractéristiques techniques", "h1"), table([
    ["Format", "VST3 (Windows 64 bits, macOS universel), mono ou stéréo ; aucune latence"],
    ["Moteur", "suréchantillonné x2 (filtres demi-bande RIF à phase linéaire), retard des filtres compensé à la lecture des têtes : l'écho tombe au temps réglé"],
    ["Machines", "12 : 2 bandes, 1 tambour magnétique, 3 BBD, 1 pédale numérique, 5 racks numériques de studio"],
    ["Temps", "1 ms à 2 s, synchro 1/32 à 1/1 (pointées, triolets), TAP ; Wide : côté droit + 7 %"],
    ["Interpolation", "Hermite en double précision au taux x2 ; glissé de vitesse de bande limité à une octave (bandes, BBD), fondu de 35 ms à gain constant (numériques)"],
    ["Fidélité", "racks numériques propres : perte à 10 kHz identique à 1 kHz à chaque répétition (écart 0,04 dB)"],
    ["Saturations", "ADAA + x2, repliement et bruit hors harmoniques entre −53 et −90 dB même entrée poussée de +18 dB"],
    ["Stabilité", "réinjection jusqu'à 120 %, sortie bornée à 0 dBFS, y compris en auto-oscillation avec saut de temps"],
    ["Charge processeur", "2 à 5 % d'un cœur (48 kHz, stéréo, 4 têtes, modulation, mesure indicative)"],
    ["MIDI", "MIDI Learn sur tous les réglages, aucun CC par défaut"],
    ["Fenêtre", "60 / 75 / 100 %, jusqu'à 150 %, jamais sous 60 % ; anti-gel v2 sous Windows"]],
    [30 * mm, W - 30 * mm], header=False)]))

def deco(c, doc):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, A4[1] - 6 * mm, A4[0], 6 * mm, stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, A4[1] - 6.8 * mm, A4[0], 0.8 * mm, stroke=0, fill=1)
    c.setFont("Pop", 7.5); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, "Timeless (NINE HANDS | DSP) · v" + VERSION)
    c.drawRightString(A4[0] - 18 * mm, 10 * mm, str(doc.page))
    c.restoreState()

# ---- Couverture « minimale » (modèle 6) : gabarit fixe commun à toutes les notices ----
COVER_NAME = "TIMELESS"; COVER_SUB = "Delays légendaires"
PEDAL_H, PEDAL_MAXW, PEDAL_TOP = 82 * mm, 115 * mm, 84 * mm
LANG_TOP = 18 * mm
NAME_TOP, NAME_PT = 194 * mm, 30
SUB_TOP, SUB_PT = 208 * mm, 10
LOGO_W, LOGO_BOTTOM = 38 * mm, 22 * mm
BAND_H = 3 * mm
def cover_bg(c, doc):
    c.saveState(); c.setFillColor(colors.black); c.rect(0, 0, A4[0], A4[1], stroke=0, fill=1)
    c.setFillColor(ACC); c.rect(0, 0, A4[0], BAND_H, stroke=0, fill=1)
    def line(text, top, font, size, cs, col):
        w = pdfmetrics.stringWidth(text, font, size) + cs * (len(text) - 1)
        t = c.beginText((A4[0] - w) / 2, A4[1] - top - size * 0.8); t.setFont(font, size); t.setCharSpace(cs)
        t.setFillColor(col); t.textOut(text); c.drawText(t)
    line("FRANÇAIS", LANG_TOP, "PopM", 8.5, 0, ACC_L)
    ci = Image.open(cover); iw, ih = ci.size
    kk = min(PEDAL_H / COVER_CH, PEDAL_MAXW / COVER_CW)
    dw, dh = iw * kk, ih * kk
    y0 = A4[1] - (PEDAL_TOP + (PEDAL_H - COVER_CH * kk) / 2) + COVER_PAD * kk
    c.drawImage(cover, (A4[0] - dw) / 2, y0 - dh, dw, dh)
    line(COVER_NAME, NAME_TOP - NAME_PT * 0.02, "Title", NAME_PT, NAME_PT * 0.5, colors.white)
    line(COVER_SUB, SUB_TOP, "Pop", SUB_PT, 1.5, colors.HexColor("#BDC4B8"))
    lw, lh = Image.open(LOGO_PNG).size
    c.drawImage(LOGO_PNG, (A4[0] - LOGO_W) / 2, LOGO_BOTTOM, LOGO_W, LOGO_W * lh / lw, mask="auto")
    c.restoreState()

doc = BaseDocTemplate(OUT, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=18 * mm,
                      title="TIMELESS - Notice v" + VERSION, author="NINE HANDS | DSP")
doc.addPageTemplates([PageTemplate(id="cover", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="fc")], onPage=cover_bg),
                      PageTemplate(id="p", frames=[Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")], onPage=deco)])
doc.build(f)
print(OUT)
