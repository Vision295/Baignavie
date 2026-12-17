"""
Simulateur de données brutes pour l'Oximeter 5 Click (puce MAX30102) porté dans un bracelet.

Ce que produit le simulateur (comme le vrai capteur) :
  * deux canaux bruts ROUGE (660 nm) et IR (880 nm), en codes d'ADC 18 bits (0..262143),
    à la fréquence d'échantillonnage choisie (par défaut 100 éch/s) ;
  * la température de la puce (résolution 0,0625 °C) ;
  * un accéléromètre 3 axes cohérent avec les artefacts de mouvement (utile si le bracelet en a un) ;
  * la VÉRITÉ TERRAIN (FC, SpO2, perfusion, activité, événements, défauts) pour évaluer vos algorithmes.

Étapes du modèle (voir le plan) :
  1. configuration du capteur (fréquence, largeur d'impulsion -> résolution, plage ADC, courant LED)
  2. gabarit d'un battement : somme de 3 gaussiennes (systolique, onde réfléchie, diastolique)
  3. suite des battements : FC, variabilité (HRV), arythmie respiratoire, extrasystoles, FA
  4. canaux IR et rouge : DC + AC, signal inversé, ratio R imposé par la SpO2 cible
  5. modulations : respiration (ligne de base, amplitude, fréquence), dérive lente
  6. perturbations : artefacts de mouvement, déplacements du bracelet, perte de contact, bruit
  7. format matériel : quantification, saturation, erreurs I2C, débordements FIFO, dérive d'horloge
  8. validation : algorithme simple FC/SpO2 comparé à la vérité terrain

Dépendances : numpy, scipy, matplotlib.
Lancer `python simulateur_oximetre.py` génère un scénario « senior » de ~8 min, un CSV,
le flux d'octets FIFO et des graphiques dans le dossier `sorties/`.

Les valeurs numériques (DC typiques, indice de perfusion, bruit, couplage au mouvement…) sont des
ordres de grandeur réalistes : recalez-les sur vos propres enregistrements avec la carte.
"""

from __future__ import annotations

import csv
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from scipy.signal import butter, find_peaks, lfilter, sosfiltfilt

# =====================================================================================
# 1. Configuration du capteur (valeurs autorisées par le MAX30102)
# =====================================================================================

LARGEUR_IMPULSION_VERS_BITS = {69: 15, 118: 16, 215: 17, 411: 18} # Durée d'allumage des LED (µs) -> résolution ADC (bits)
FREQUENCES_AUTORISEES = (50, 100, 200, 400, 800, 1000, 1600, 3200) # Nb d'échantillons par seconde (100 recommandé)
PLAGES_ADC_NA = (2048, 4096, 8192, 16384) # Courant maximal mesurable en nanoampères (nA) : 2,048/4,096/8,192/16,384 nA
CODE_MAX = 2**18 - 1  # le champ de données FIFO fait toujours 18 bits

# Valeurs de référence par position, pour une LED à 7 mA, plage 16384 nA et impulsion 411 µs.
# IP IR = AC / DC. Correspond à la part du signal qui pulse
# couplage : variation relative du DC pour 1 g d'accélération. 
REFERENCES_POSITION = {
    #            DC IR    DC rouge  IP IR   bruit IR  bruit rouge  couplage mouvement
    "poignet": dict(dc_ir=110_000, dc_rouge=55_000, ip_ir=0.006, bruit_ir=25.0, bruit_rouge=35.0, couplage=0.04),
    "doigt":   dict(dc_ir=140_000, dc_rouge=105_000, ip_ir=0.020, bruit_ir=15.0, bruit_rouge=20.0, couplage=0.015),
}


@dataclass
class ConfigCapteur:
    """Réglages des registres du MAX30102 (mode SpO2 : LED1 = rouge, LED2 = IR)."""

    fs: int = 100                       # SPO2_SR : échantillons par seconde
    largeur_impulsion_us: int = 411     # LED_PW : 69/118/215/411 µs -> 15/16/17/18 bits
    plage_adc_na: int = 16384           # SPO2_ADC_RGE : 2048/4096/8192/16384 nA
    courant_led_rouge_ma: float = 7.0   # LED1_PA (0..51 mA)
    courant_led_ir_ma: float = 7.0      # LED2_PA (0..51 mA)
    position: str = "poignet"           # "poignet" ou "doigt"

    def __post_init__(self):
        if self.fs not in FREQUENCES_AUTORISEES:
            raise ValueError(f"fs doit être dans {FREQUENCES_AUTORISEES}")
        if self.largeur_impulsion_us not in LARGEUR_IMPULSION_VERS_BITS:
            raise ValueError(f"largeur_impulsion_us doit être dans {tuple(LARGEUR_IMPULSION_VERS_BITS)}")
        if self.plage_adc_na not in PLAGES_ADC_NA:
            raise ValueError(f"plage_adc_na doit être dans {PLAGES_ADC_NA}")
        if self.position not in REFERENCES_POSITION:
            raise ValueError(f"position doit être dans {tuple(REFERENCES_POSITION)}")

    @property
    def bits(self) -> int:
        return LARGEUR_IMPULSION_VERS_BITS[self.largeur_impulsion_us]

    @property
    def pas_quantification(self) -> int:
        # Les données sont justifiées à gauche dans le champ 18 bits : en 16 bits, les 2 LSB valent 0.
        # le pas minimal entre deux valeurs successives
        return 2 ** (18 - self.bits)

    def gain_relatif(self, courant_ma: float) -> float:
        """Le DC est ~proportionnel au courant LED, à la durée d'impulsion et à 1/plage ADC."""
        return (courant_ma / 7.0) * (16384 / self.plage_adc_na)


@dataclass
class ProfilPatient:
    """Paramètres physiologiques propres à la personne."""

    rigidite_arterielle: float = 0.7    # 0 = jeune (incisure dicrote nette), 1 = artères très rigides
    indice_perfusion_ir: float | None = None  # AC/DC IR au repos ; None = valeur type de la position
    variabilite_fc: float = 0.02        # écart-type relatif des intervalles RR (plus faible chez le senior)
    amplitude_rsa: float = 0.015        # arythmie sinusale respiratoire (modulation relative des RR)
    taux_extrasystoles: float = 0.01    # probabilité d'une extrasystole à chaque battement sinusal
    tremblement_g: float = 0.01         # tremblement physiologique ~5 Hz vu par l'accéléromètre


@dataclass
class ParametresDefauts:
    """Bruit, artefacts et défauts matériels. Mettre à 0 pour les désactiver."""

    bruit_ir: float | None = None           # écart-type du bruit blanc en codes (None = valeur de la position)
    bruit_rouge: float | None = None
    couplage_mouvement: float | None = None  # variation relative du DC par g d'accélération dynamique
    taux_sauts_par_s: float = 0.05          # déplacements du bracelet pendant l'activité,
    derive_dc_relative: float = 0.01        # dérive lente du DC (pression du bracelet, température)
    proba_erreur_i2c: float = 2e-4          # par échantillon : lecture à 0x00000 ou 0x3FFFF
    debordements_fifo_par_min: float = 0.3  # le MCU lit trop tard : des échantillons sont perdus
    derive_horloge_std: float = 0.003       # tolérance de l'oscillateur interne (fs réelle ≠ fs nominale)
    dc_sans_contact: float = 1500.0         # lumière parasite lorsque le bracelet ne touche plus la peau


# =====================================================================================
# Scénario : une suite de segments (activité, FC, SpO2…) avec transitions progressives
# =====================================================================================

@dataclass
class Segment:
    duree_s: float
    fc_bpm: float = 72.0
    spo2: float = 97.0
    perfusion: float = 1.0          # multiplicateur de l'indice de perfusion (vasoconstriction, malaise…)
    resp_par_min: float = 15.0
    activite: str = "repos"         # "repos", "marche", "allonge", "chute"
    rythme: str = "sinusal"         # "sinusal" ou "fa" (fibrillation auriculaire)
    contact: bool = True            # False = le capteur ne touche plus la peau
    etiquette: str = "normal"       # nom de l'événement (vérité terrain)
    transition_s: float = 10.0      # durée de la rampe depuis les valeurs du segment précédent


def scenario_senior() -> list[Segment]:
    """Scénario de démonstration (~8 min) orienté détection de malaise chez la personne âgée."""
    return [
        Segment(90, fc_bpm=72, spo2=97, resp_par_min=15, activite="repos", etiquette="repos"),
        Segment(90, fc_bpm=95, spo2=96, resp_par_min=20, perfusion=1.2, activite="marche", etiquette="marche"),
        Segment(60, fc_bpm=75, spo2=97, resp_par_min=16, activite="repos", etiquette="récupération"),
        Segment(60, fc_bpm=66, spo2=86, resp_par_min=10, activite="allonge", etiquette="désaturation",
                transition_s=45),
        Segment(45, fc_bpm=64, spo2=95, resp_par_min=12, activite="allonge", etiquette="fin désaturation",
                transition_s=30),
        Segment(60, fc_bpm=105, spo2=95, perfusion=0.8, resp_par_min=16, activite="repos", rythme="fa",
                etiquette="fibrillation auriculaire", transition_s=5),
        Segment(30, fc_bpm=42, spo2=95, perfusion=0.35, resp_par_min=18, activite="repos",
                etiquette="malaise vagal", transition_s=15),
        Segment(8, fc_bpm=50, spo2=95, perfusion=0.4, resp_par_min=20, activite="chute", etiquette="chute",
                transition_s=3),
        Segment(10, fc_bpm=60, spo2=95, perfusion=0.5, resp_par_min=18, activite="allonge", contact=False,
                etiquette="perte de contact", transition_s=5),
        Segment(40, fc_bpm=70, spo2=96, perfusion=0.8, resp_par_min=16, activite="allonge",
                etiquette="récupération allongé", transition_s=20),
    ]


def _courbes_scenario(segments: list[Segment], t: np.ndarray):
    """Valeurs cibles échantillon par échantillon (temps physiologique réel)."""
    n = len(t)
    cles_num = ("fc_bpm", "spo2", "perfusion", "resp_par_min")
    num = {k: np.zeros(n) for k in cles_num}
    cat = {k: np.empty(n, dtype=object) for k in ("activite", "rythme", "etiquette")}
    contact = np.zeros(n, dtype=bool)
    debuts = []
    t0 = 0.0
    precedent = None
    for i, seg in enumerate(segments):
        t1 = t0 + seg.duree_s if i < len(segments) - 1 else np.inf
        m = (t >= t0) & (t < t1)
        debuts.append((t0, seg))
        for k in cles_num:
            v = getattr(seg, k)
            if precedent is None or seg.transition_s <= 0:
                num[k][m] = v
            else:
                v0 = getattr(precedent, k)
                frac = np.clip((t[m] - t0) / seg.transition_s, 0, 1)
                num[k][m] = v0 + (v - v0) * frac
        for k in cat:
            cat[k][m] = getattr(seg, k)
        contact[m] = seg.contact
        precedent = seg
        t0 += seg.duree_s
    return num, cat, contact, debuts


# =====================================================================================
# Outils
# =====================================================================================

def _bruit_lent(n: int, fs: float, f_coupure: float, std: float, rng) -> np.ndarray:
    """Bruit gaussien filtré passe-bas, normalisé à l'écart-type demandé."""
    if std == 0:
        return np.zeros(n)
    sos = butter(2, f_coupure, "lowpass", fs=fs, output="sos")
    y = sosfiltfilt(sos, rng.normal(0, 1, n))
    return y / (y.std() + 1e-12) * std


def _decroissance(impulsions: np.ndarray, tau_s: float, fs: float) -> np.ndarray:
    """Chaque impulsion produit un saut qui revient à 0 de façon exponentielle (constante tau)."""
    a = np.exp(-1.0 / (tau_s * fs))
    return lfilter([1.0], [1.0, -a], impulsions)


# Calibration empirique utilisée dans le code de référence Maxim : SpO2 = -45,06 R² + 30,354 R + 94,845
def spo2_depuis_R(R):
    return -45.060 * R**2 + 30.354 * R + 94.845


def R_depuis_spo2(spo2):
    """Inverse de la calibration Maxim (branche décroissante, R > 0,337)."""
    spo2 = np.minimum(spo2, 99.9)
    disc = 30.354**2 - 4 * 45.060 * (spo2 - 94.845)
    return (30.354 + np.sqrt(np.maximum(disc, 0))) / (2 * 45.060)


# =====================================================================================
# 2. Gabarit d'un battement : somme de 3 gaussiennes
# =====================================================================================

T_REF = 60 / 72  # durée d'un battement à 72 bpm


def parametres_gaussiennes(T: float, rigidite: float):
    """Amplitudes, centres (s) et largeurs (s) des 3 gaussiennes pour un battement de durée T.

    Gaussienne 1 : onde systolique ; 2 : onde réfléchie (arrive plus tôt si les artères sont rigides) ;
    3 : onde diastolique (après l'incisure dicrote, s'atténue avec l'âge).
    """
    s = (T / T_REF) ** 0.6  # les ondes se resserrent quand la FC augmente (moins que proportionnellement)
    a = np.array([1.0, 0.40 + 0.25 * rigidite, 0.30 * (1 - 0.6 * rigidite)])
    mu = np.array([0.15, 0.30 - 0.08 * rigidite, 0.45]) * s
    sig = np.array([0.055, 0.07, 0.10]) * s
    return a, mu, sig


def gabarit_battement(t_rel: np.ndarray, T: float, rigidite: float, alea_a=None, alea_mu=None):
    a, mu, sig = parametres_gaussiennes(T, rigidite)
    if alea_a is not None:
        a = a * (1 + alea_a)
    if alea_mu is not None:
        mu = mu * (1 + alea_mu)
    return np.sum(a[:, None] * np.exp(-((t_rel[None, :] - mu[:, None]) ** 2) / (2 * sig[:, None] ** 2)), axis=0)


def _norme_gabarit(rigidite: float) -> float:
    tt = np.arange(0, 1.5, 0.001)
    return float(gabarit_battement(tt, T_REF, rigidite).max())


# =====================================================================================
# 3. Suite des battements
# =====================================================================================

def _generer_battements(t, fc, rythme, phase_resp, patient: ProfilPatient, rng):
    """Retourne les instants de début, durées, amplitudes et types de chaque battement."""
    n = len(t)
    debuts, durees, amplitudes, types = [], [], [], []
    tk = rng.uniform(0, 0.5)
    ar = 0.0  # composante lente (basse fréquence) de la variabilité
    k_ar = 0.9
    while tk < t[-1]:
        i = min(np.searchsorted(t, tk), n - 1)
        rr0 = 60.0 / fc[i]
        if rythme[i] == "fa":
            # Fibrillation auriculaire : RR très irréguliers, pulsations faibles après un RR court
            rr = float(np.clip(rr0 * np.exp(rng.normal(0, 0.17)), 0.3, 2.5))
            amp = float(np.clip(rr / rr0, 0.4, 1.3) ** 0.8)
            debuts.append(tk); durees.append(rr); amplitudes.append(amp); types.append("fa")
            tk += rr
            continue
        ar = k_ar * ar + rng.normal(0, patient.variabilite_fc * np.sqrt(1 - k_ar**2))
        rsa = patient.amplitude_rsa * np.sin(phase_resp[i])  # la FC accélère à l'inspiration
        rr = float(np.clip(rr0 * (1 + ar - rsa), 0.3, 2.5))
        if rng.random() < patient.taux_extrasystoles:
            # Extrasystole : battement prématuré et faible, puis repos compensateur
            debuts.append(tk); durees.append(0.6 * rr); amplitudes.append(1.0); types.append("sinusal")
            debuts.append(tk + 0.6 * rr); durees.append(1.4 * rr); amplitudes.append(0.45)
            types.append("extrasystole")
            tk += 2 * rr
        else:
            debuts.append(tk); durees.append(rr); amplitudes.append(1.0); types.append("sinusal")
            tk += rr
    return np.array(debuts), np.array(durees), np.array(amplitudes), np.array(types, dtype=object)


def _onde_pulsatile(t, debuts, durees, amplitudes, rigidite, rng):
    """Somme des gabarits de tous les battements (normalisée : pic d'un battement nominal = 1)."""
    pulsation = np.zeros(len(t))
    norme = _norme_gabarit(rigidite)
    for o, T, amp in zip(debuts, durees, amplitudes):
        s = (T / T_REF) ** 0.6
        i0 = np.searchsorted(t, o)
        i1 = np.searchsorted(t, o + 0.95 * s)
        if i1 <= i0:
            continue
        amp_alea = amp * (1 + rng.normal(0, 0.04))
        forme = gabarit_battement(t[i0:i1] - o, T, rigidite,
                                  alea_a=rng.normal(0, 0.05, 3), alea_mu=rng.normal(0, 0.03, 3))
        pulsation[i0:i1] += amp_alea * forme / norme
    return pulsation


# =====================================================================================
# 6a. Accéléromètre et artefacts de mouvement (générés à partir des mêmes événements)
# =====================================================================================

ORIENTATIONS = {  # direction moyenne de la gravité dans le repère du bracelet
    "repos": (0.10, 0.20, 0.97),
    "marche": (0.60, 0.10, 0.80),
    "allonge": (0.90, 0.10, 0.30),
    "chute": (0.95, 0.00, 0.20),
}


def _accelerometre(t, activite, debuts_segments, patient, fs, rng):
    n = len(t)
    grav = np.array([ORIENTATIONS[a] for a in activite], dtype=float)
    grav /= np.linalg.norm(grav, axis=1, keepdims=True)
    grav = sosfiltfilt(butter(2, 0.5, "lowpass", fs=fs, output="sos"), grav, axis=0)  # changements de posture doux

    acc = grav.copy()
    marche = (activite == "marche").astype(float)
    if marche.any():
        f_bras = 0.9 + _bruit_lent(n, fs, 0.05, 0.05, rng)  # balancement du bras ~0,9 Hz, pas ~1,8 Hz
        ph = 2 * np.pi * np.cumsum(f_bras) / fs
        acc[:, 0] += marche * (0.35 * np.sin(ph) + 0.08 * np.sin(2 * ph + 0.5))
        acc[:, 1] += marche * 0.15 * np.sin(2 * ph + 1.0)
        acc[:, 2] += marche * (0.25 * np.sin(2 * ph) + 0.10 * np.sin(ph + 2.0))
        acc += marche[:, None] * rng.normal(0, 0.05, (n, 3))

    for t0, seg in debuts_segments:
        if seg.activite != "chute":
            continue
        i0 = np.searchsorted(t, t0)
        i_impact = np.searchsorted(t, t0 + 0.4)
        acc[i0:i_impact] *= 0.15  # chute libre : la norme de l'accélération tombe vers 0
        direction = rng.normal(0, 1, 3)
        direction /= np.linalg.norm(direction)
        choc = np.exp(-((t - t[min(i_impact, n - 1)]) ** 2) / (2 * 0.04**2))
        acc += 2.8 * choc[:, None] * direction[None, :]
        rebond = np.exp(-((t - t[min(i_impact, n - 1)] - 0.25) ** 2) / (2 * 0.06**2))
        acc += 0.8 * rebond[:, None] * -direction[None, :]

    tremblement = patient.tremblement_g * np.sin(2 * np.pi * 5.2 * t + rng.uniform(0, 2 * np.pi))
    acc[:, 1] += tremblement
    acc += rng.normal(0, 0.01, (n, 3))  # bruit propre de l'accéléromètre
    return acc


def _artefacts_mouvement(acc, activite, couplage, defauts: ParametresDefauts, debuts_segments, t, fs, rng):
    """Variation relative du DC due au mouvement, pour IR et rouge (couplages légèrement différents)."""
    n = len(t)
    sos_bf = butter(2, 0.3, "lowpass", fs=fs, output="sos")
    dyn = acc - sosfiltfilt(sos_bf, acc, axis=0)
    dyn = sosfiltfilt(butter(2, [0.3, 6.0], "bandpass", fs=fs, output="sos"), dyn, axis=0)

    g_ir = rng.normal(0, 1, 3)
    g_ir /= np.linalg.norm(g_ir)
    g_rouge = g_ir + rng.normal(0, 0.3, 3)
    g_rouge = g_rouge / np.linalg.norm(g_rouge) * 1.3  # le rouge est un peu plus sensible

    art_ir = couplage * dyn @ g_ir
    art_rouge = couplage * dyn @ g_rouge

    # Déplacements du bracelet sur la peau : sauts de DC qui se résorbent en quelques secondes
    actif = np.isin(activite, ["marche"])
    impulsions = np.zeros(n)
    tirage = rng.random(n) < defauts.taux_sauts_par_s / fs
    impulsions[tirage & actif] = rng.normal(0, 0.01, (tirage & actif).sum())
    for t0, seg in debuts_segments:
        if seg.activite == "chute":
            impulsions[min(np.searchsorted(t, t0 + 0.4), n - 1)] += rng.choice([-1, 1]) * 0.08
    sauts = _decroissance(impulsions, 3.0, fs)
    return art_ir + sauts, art_rouge + 1.1 * sauts


# =====================================================================================
# Résultat
# =====================================================================================

@dataclass
class ResultatSimulation:
    config: ConfigCapteur
    t_s: np.ndarray            # horodatage côté MCU (n / fs nominale), avec trous si FIFO perdue
    rouge: np.ndarray          # codes ADC bruts (entiers)
    ir: np.ndarray
    acc_g: np.ndarray          # accéléromètre (n, 3) en g
    temperature_c: np.ndarray  # température de la puce (mise à jour chaque seconde)
    verite: dict = field(default_factory=dict)
    battements: dict = field(default_factory=dict)

    def vers_csv(self, chemin: str | Path):
        cles = ["fc_bpm", "spo2", "perfusion", "resp_par_min", "activite", "rythme", "etiquette",
                "contact", "defaut", "ir_propre", "rouge_propre"]
        with open(chemin, "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(["t_s", "rouge", "ir", "acc_x_g", "acc_y_g", "acc_z_g", "temperature_c"]
                       + [f"verite_{k}" for k in cles])
            for i in range(len(self.t_s)):
                w.writerow([f"{self.t_s[i]:.3f}", int(self.rouge[i]), int(self.ir[i]),
                            f"{self.acc_g[i, 0]:.4f}", f"{self.acc_g[i, 1]:.4f}", f"{self.acc_g[i, 2]:.4f}",
                            f"{self.temperature_c[i]:.4f}"]
                           + [_formater(self.verite[k][i]) for k in cles])

    def octets_fifo(self) -> bytes:
        """Flux tel que lu dans FIFO_DATA (registre 0x07) en mode SpO2 : 6 octets par échantillon,
        3 octets rouge (LED1) puis 3 octets IR (LED2), poids fort en premier, bits 23..18 à 0."""
        donnees = np.empty((len(self.rouge), 6), dtype=np.uint8)
        for j, canal in enumerate((self.rouge, self.ir)):
            v = canal.astype(np.uint32) & 0x3FFFF
            donnees[:, 3 * j] = (v >> 16) & 0xFF
            donnees[:, 3 * j + 1] = (v >> 8) & 0xFF
            donnees[:, 3 * j + 2] = v & 0xFF
        return donnees.tobytes()


def _formater(v):
    if isinstance(v, (float, np.floating)):
        return f"{v:.3f}"
    if isinstance(v, (bool, np.bool_)):
        return int(v)
    return v


def decoder_fifo(octets: bytes):
    """Fonction inverse, utile pour tester votre code embarqué de lecture de FIFO."""
    b = np.frombuffer(octets, dtype=np.uint8).reshape(-1, 6).astype(np.uint32)
    rouge = ((b[:, 0] << 16) | (b[:, 1] << 8) | b[:, 2]) & 0x3FFFF
    ir = ((b[:, 3] << 16) | (b[:, 4] << 8) | b[:, 5]) & 0x3FFFF
    return rouge, ir


# =====================================================================================
# Simulation complète
# =====================================================================================

def simuler(segments: list[Segment], config: ConfigCapteur | None = None,
            patient: ProfilPatient | None = None, defauts: ParametresDefauts | None = None,
            graine: int | None = None) -> ResultatSimulation:
    config = config or ConfigCapteur()
    patient = patient or ProfilPatient()
    defauts = defauts or ParametresDefauts()
    rng = np.random.default_rng(graine)
    ref = REFERENCES_POSITION[config.position]
    fs = config.fs

    # --- 7c. Horloge : le MCU suppose fs nominale, l'oscillateur réel dérive légèrement
    n = int(round(sum(s.duree_s for s in segments) * fs))
    epsilon = rng.normal(0, defauts.derive_horloge_std)
    t_reel = np.arange(n) / (fs * (1 + epsilon))
    t_hote = np.arange(n) / fs

    # --- Scénario
    num, cat, contact, debuts_segments = _courbes_scenario(segments, t_reel)
    fc, spo2, perfusion, resp = num["fc_bpm"], num["spo2"], num["perfusion"], num["resp_par_min"]
    activite, rythme = cat["activite"], cat["rythme"]

    # --- 5. Respiration (phase continue même quand la fréquence varie)
    phase_resp = 2 * np.pi * np.cumsum(resp / 60.0) / fs

    # --- 2 & 3. Battements et onde pulsatile
    debuts, durees, amplitudes, types = _generer_battements(t_reel, fc, rythme, phase_resp, patient, rng)
    pulsation = _onde_pulsatile(t_reel, debuts, durees, amplitudes, patient.rigidite_arterielle, rng)

    # --- 4. Canaux IR et rouge
    ip_base = patient.indice_perfusion_ir if patient.indice_perfusion_ir is not None else ref["ip_ir"]
    ip_ir = ip_base * perfusion * (1 + 0.10 * np.sin(phase_resp + np.pi / 3))  # modulation d'amplitude (AM)
    R = R_depuis_spo2(spo2)
    ip_rouge = R * ip_ir

    dc_ir = ref["dc_ir"] * config.gain_relatif(config.courant_led_ir_ma)
    dc_rouge = ref["dc_rouge"] * config.gain_relatif(config.courant_led_rouge_ma)

    ligne_base = 0.5 * ip_base * np.sin(phase_resp)                        # modulation de ligne de base (BW)
    derive = _bruit_lent(n, fs, 0.01, defauts.derive_dc_relative, rng)     # dérive lente
    derive_rouge = derive + _bruit_lent(n, fs, 0.01, 0.2 * defauts.derive_dc_relative, rng)

    # Le signal BAISSE à la systole (plus de sang = plus d'absorption)
    ir_propre = dc_ir * (1 + derive + ligne_base) * (1 - ip_ir * pulsation)
    rouge_propre = dc_rouge * (1 + derive_rouge + ligne_base) * (1 - ip_rouge * pulsation)

    # --- 6. Mouvement
    acc = _accelerometre(t_reel, activite, debuts_segments, patient, fs, rng)
    couplage = defauts.couplage_mouvement if defauts.couplage_mouvement is not None else ref["couplage"]
    art_ir, art_rouge = _artefacts_mouvement(acc, activite, couplage, defauts, debuts_segments, t_reel, fs, rng)
    ir_sig = ir_propre * (1 + art_ir)
    rouge_sig = rouge_propre * (1 + art_rouge)

    # --- 6b. Perte de contact : transition rapide vers la seule lumière parasite
    c = sosfiltfilt(butter(2, 3.0, "lowpass", fs=fs, output="sos"), contact.astype(float))
    c = np.clip(c, 0, 1)
    parasite = defauts.dc_sans_contact * (1 + _bruit_lent(n, fs, 0.5, 0.1, rng))
    ir_sig = c * ir_sig + (1 - c) * parasite
    rouge_sig = c * rouge_sig + (1 - c) * 0.8 * parasite

    # --- 6c. Bruit blanc (électronique + résidu de lumière ambiante après l'ALC)
    bruit_ir = defauts.bruit_ir if defauts.bruit_ir is not None else ref["bruit_ir"]
    bruit_rouge = defauts.bruit_rouge if defauts.bruit_rouge is not None else ref["bruit_rouge"]
    ir_sig = ir_sig + rng.normal(0, bruit_ir, n)
    rouge_sig = rouge_sig + rng.normal(0, bruit_rouge, n)

    # --- 7a. Quantification et saturation de l'ADC
    pas = config.pas_quantification
    code_max = CODE_MAX - (pas - 1)
    ir_code = np.clip(np.round(ir_sig / pas) * pas, 0, code_max).astype(np.int64)
    rouge_code = np.clip(np.round(rouge_sig / pas) * pas, 0, code_max).astype(np.int64)

    defaut = np.full(n, "", dtype=object)
    defaut[(ir_code >= code_max) | (rouge_code >= code_max)] = "saturation"

    # --- 7b. Erreurs de lecture I2C
    err = rng.random(n) < defauts.proba_erreur_i2c
    valeurs_err = rng.choice([0, 0x3FFFF], size=err.sum())
    ir_code[err] = valeurs_err
    rouge_code[err] = valeurs_err
    defaut[err] = "erreur_i2c"

    # --- Température de la puce : chauffe au contact de la peau, refroidit sinon
    temp = np.empty(n)
    temp[0] = 25.0
    cible = np.where(contact, 33.0, 27.0)
    alpha = 1.0 / (180.0 * fs)
    for i in range(1, n):
        temp[i] = temp[i - 1] + alpha * (cible[i] - temp[i - 1])
    temp = temp[(np.arange(n) // fs) * fs]                         # une mesure par seconde
    temp = np.round((temp + rng.normal(0, 0.03, n)) / 0.0625) * 0.0625  # résolution 0,0625 °C

    # --- 7d. Débordements de FIFO : des blocs d'échantillons sont perdus
    garder = np.ones(n, dtype=bool)
    nb_debord = rng.poisson(defauts.debordements_fifo_par_min * n / fs / 60)
    for _ in range(nb_debord):
        i0 = rng.integers(0, n)
        longueur = rng.integers(5, 60)
        garder[i0:i0 + longueur] = False
        if i0 + longueur < n:
            defaut[i0 + longueur] = "trou_fifo_avant" if defaut[i0 + longueur] == "" else defaut[i0 + longueur]

    verite = dict(fc_bpm=fc, spo2=spo2, perfusion=perfusion, resp_par_min=resp, activite=activite,
                  rythme=rythme, etiquette=cat["etiquette"], contact=contact, defaut=defaut,
                  ir_propre=ir_propre, rouge_propre=rouge_propre, t_reel_s=t_reel)
    verite = {k: v[garder] for k, v in verite.items()}

    return ResultatSimulation(
        config=config, t_s=t_hote[garder], rouge=rouge_code[garder], ir=ir_code[garder],
        acc_g=acc[garder], temperature_c=temp[garder], verite=verite,
        battements=dict(debut_s=debuts, duree_s=durees, amplitude=amplitudes, type=types),
    )


# =====================================================================================
# 8. Validation : algorithme simple de FC et SpO2 (rapport des rapports, calibration Maxim)
# =====================================================================================

def estimer_fc_spo2(t, rouge, ir, fs, fenetre_s=8.0, pas_s=2.0, seuil_contact=20_000):
    rouge = np.asarray(rouge, dtype=float)
    ir = np.asarray(ir, dtype=float)
    invalide = (ir <= 0) | (ir >= 0x3FFFF) | (rouge <= 0) | (rouge >= 0x3FFFF)
    # Rééchantillonnage sur une grille régulière (comble les trous FIFO et les erreurs I2C)
    t_u = np.arange(t[0], t[-1], 1 / fs)
    ir_u = np.interp(t_u, t[~invalide], ir[~invalide])
    r_u = np.interp(t_u, t[~invalide], rouge[~invalide])
    sos = butter(2, [0.5, 4.0], "bandpass", fs=fs, output="sos")
    ir_f, r_f = sosfiltfilt(sos, ir_u), sosfiltfilt(sos, r_u)

    centres, fcs, spo2s = [], [], []
    w = int(fenetre_s * fs)
    for i0 in range(0, len(t_u) - w, int(pas_s * fs)):
        sl = slice(i0, i0 + w)
        centres.append(t_u[i0 + w // 2])
        dc_ir, dc_r = ir_u[sl].mean(), r_u[sl].mean()
        if dc_ir < seuil_contact:
            fcs.append(np.nan); spo2s.append(np.nan)
            continue
        x = -ir_f[sl]  # pics systoliques = minima du signal brut
        pics, _ = find_peaks(x, distance=int(0.33 * fs), prominence=0.3 * x.std())
        fcs.append(60 * fs / np.median(np.diff(pics)) if len(pics) >= 3 else np.nan)
        ac_ir = np.percentile(ir_f[sl], 95) - np.percentile(ir_f[sl], 5)
        ac_r = np.percentile(r_f[sl], 95) - np.percentile(r_f[sl], 5)
        R = (ac_r / dc_r) / (ac_ir / dc_ir)
        spo2s.append(float(np.clip(spo2_depuis_R(R), 0, 100)))
    return np.array(centres), np.array(fcs), np.array(spo2s)


def rapport_validation(res: ResultatSimulation, estim):
    t_c, fc_est, spo2_est = estim
    idx = np.clip(np.searchsorted(res.t_s, t_c), 0, len(res.t_s) - 1)
    fc_vrai = res.verite["fc_bpm"][idx]
    spo2_vrai = res.verite["spo2"][idx]
    etiq = res.verite["etiquette"][idx]
    lignes = [f"{'segment':28s} {'MAE FC (bpm)':>13s} {'MAE SpO2 (%)':>13s} {'fenêtres valides':>17s}"]
    for e in dict.fromkeys(etiq):
        m = etiq == e
        ok = m & ~np.isnan(fc_est) & ~np.isnan(spo2_est)
        if ok.any():
            mae_fc = np.mean(np.abs(fc_est[ok] - fc_vrai[ok]))
            mae_sp = np.mean(np.abs(spo2_est[ok] - spo2_vrai[ok]))
            lignes.append(f"{e:28s} {mae_fc:13.1f} {mae_sp:13.1f} {ok.sum():>8d}/{m.sum():<8d}")
        else:
            lignes.append(f"{e:28s} {'-':>13s} {'-':>13s} {0:>8d}/{m.sum():<8d}")
    return "\n".join(lignes)


# =====================================================================================
# Graphiques
# =====================================================================================

def tracer(res: ResultatSimulation, estim, dossier: Path, patient: ProfilPatient):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    v = res.verite
    t = res.t_s
    etiq = v["etiquette"]
    changements = [0] + [i for i in range(1, len(etiq)) if etiq[i] != etiq[i - 1]] + [len(etiq)]

    def zones(ax):
        for k, (a, b) in enumerate(zip(changements[:-1], changements[1:])):
            ax.axvspan(t[a], t[b - 1], color="0.92" if k % 2 else "white", lw=0)

    # --- Vue d'ensemble
    fig, axes = plt.subplots(5, 1, figsize=(15, 13), sharex=True)
    for ax in axes:
        zones(ax)
    axes[0].plot(t, res.ir, lw=0.4, color="#8b1e3f")
    axes[0].set_ylabel("IR (codes)")
    for a, b in zip(changements[:-1], changements[1:]):
        axes[0].text((t[a] + t[b - 1]) / 2, axes[0].get_ylim()[1], etiq[a], ha="center", va="bottom",
                     fontsize=8, rotation=20)
    axes[1].plot(t, res.rouge, lw=0.4, color="#d62728")
    axes[1].set_ylabel("Rouge (codes)")
    axes[2].plot(t, np.linalg.norm(res.acc_g, axis=1), lw=0.4, color="#555")
    axes[2].set_ylabel("|acc| (g)")
    t_c, fc_est, spo2_est = estim
    axes[3].plot(t, v["fc_bpm"], color="k", label="vérité")
    axes[3].plot(t_c, fc_est, ".", color="#1f77b4", label="estimée")
    axes[3].set_ylabel("FC (bpm)")
    axes[3].legend(loc="upper right")
    axes[4].plot(t, v["spo2"], color="k", label="vérité")
    axes[4].plot(t_c, spo2_est, ".", color="#2ca02c", label="estimée")
    axes[4].set_ylim(70, 102)
    axes[4].set_ylabel("SpO2 (%)")
    axes[4].set_xlabel("temps (s)")
    axes[4].legend(loc="lower right")
    fig.tight_layout()
    fig.savefig(dossier / "vue_ensemble.png", dpi=120)
    plt.close(fig)

    # --- Zooms : signal propre vs signal capteur
    choix = [e for e in ("repos", "marche", "désaturation", "fibrillation auriculaire", "malaise vagal", "chute")
             if e in set(etiq)]
    fig, axes = plt.subplots(len(choix), 1, figsize=(14, 2.6 * len(choix)))
    for ax, e in zip(np.atleast_1d(axes), choix):
        idx = np.where(etiq == e)[0]
        i0 = idx[len(idx) // 2] if e != "chute" else idx[0]
        sl = slice(max(i0 - 2 * res.config.fs, 0), i0 + 8 * res.config.fs)
        ax.plot(t[sl], v["ir_propre"][sl], color="k", lw=1, label="IR propre (physiologie seule)")
        ax.plot(t[sl], res.ir[sl], color="#8b1e3f", lw=0.8, alpha=0.8, label="IR capteur")
        ax.set_title(e, fontsize=10, loc="left")
        ax.set_ylabel("codes")
        ax.legend(loc="upper right", fontsize=8)
    np.atleast_1d(axes)[-1].set_xlabel("temps (s)")
    fig.tight_layout()
    fig.savefig(dossier / "zooms.png", dpi=120)
    plt.close(fig)

    # --- Gabarit d'un battement : décomposition en gaussiennes, jeune vs senior
    fig, axes = plt.subplots(1, 2, figsize=(12, 4), sharey=True)
    tt = np.linspace(0, T_REF, 400)
    for ax, rig, titre in ((axes[0], 0.0, "jeune (rigidité 0)"),
                           (axes[1], patient.rigidite_arterielle, f"senior (rigidité {patient.rigidite_arterielle})")):
        a, mu, sig = parametres_gaussiennes(T_REF, rig)
        norme = _norme_gabarit(rig)
        for k, nom in enumerate(("systolique", "réfléchie", "diastolique")):
            ax.plot(tt, a[k] * np.exp(-((tt - mu[k]) ** 2) / (2 * sig[k] ** 2)) / norme, "--", label=nom)
        ax.plot(tt, gabarit_battement(tt, T_REF, rig) / norme, "k", lw=2, label="somme")
        ax.set_title(titre)
        ax.set_xlabel("temps dans le battement (s)")
        ax.legend()
    axes[0].set_ylabel("onde pulsatile (normalisée)")
    fig.tight_layout()
    fig.savefig(dossier / "gabarit_battement.png", dpi=120)
    plt.close(fig)


# =====================================================================================
# Démonstration
# =====================================================================================

if __name__ == "__main__":
    dossier = Path(__file__).with_name("sorties")
    dossier.mkdir(exist_ok=True)

    config = ConfigCapteur(fs=100, largeur_impulsion_us=411, plage_adc_na=16384, position="poignet")
    patient = ProfilPatient(rigidite_arterielle=0.7)
    res = simuler(scenario_senior(), config, patient, graine=42)

    res.vers_csv(dossier / "donnees_oximetre.csv")
    (dossier / "fifo_brut.bin").write_bytes(res.octets_fifo())
    r, i = decoder_fifo(res.octets_fifo())
    assert np.array_equal(r, res.rouge) and np.array_equal(i, res.ir), "encodage FIFO incohérent"

    estim = estimer_fc_spo2(res.t_s, res.rouge, res.ir, config.fs)
    tracer(res, estim, dossier, patient)

    d = res.verite["defaut"]
    print(f"{len(res.t_s)} échantillons ({res.t_s[-1]:.0f} s), {len(res.battements['debut_s'])} battements")
    print(f"IR : min {res.ir.min()}  médiane {int(np.median(res.ir))}  max {res.ir.max()}")
    print(f"Rouge : min {res.rouge.min()}  médiane {int(np.median(res.rouge))}  max {res.rouge.max()}")
    print(f"Défauts : {np.sum(d == 'erreur_i2c')} erreurs I2C, {np.sum(d == 'saturation')} saturations, "
          f"{np.sum(d == 'trou_fifo_avant')} trous FIFO")
    print()
    print(rapport_validation(res, estim))
    print(f"\nFichiers écrits dans {dossier}")
