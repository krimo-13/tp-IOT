/* ============================================================
   TP IoT — Logique (version simple)
   ============================================================ */

// Les 4 capteurs. "dec" = nombre de décimales, "seuil" = condition d'alerte.
const CAPTEURS = [
  { cle: "temperature", nom: "Température", unite: "°C",  base: 22,   step: 0.4, min: 15,  max: 40,   dec: 1, seuil: v => v > 30 },
  { cle: "humidite",    nom: "Humidité",    unite: "%",   base: 50,   step: 1.2, min: 20,  max: 95,   dec: 0, seuil: v => v > 70 },
  { cle: "pression",    nom: "Pression",    unite: "hPa", base: 1013, step: 0.8, min: 970, max: 1040, dec: 1, seuil: v => v < 1000 },
  { cle: "mouvement",   nom: "Mouvement",   unite: "0/1", base: 0,    step: 1,   min: 0,   max: 1,    dec: 0, escalier: true, seuil: v => v >= 1 }
];

const NB_POINTS = 60;   // points affichés par courbe

// Données de chaque lab (historique + valeur actuelle par capteur)
function nouveauLab(decalage) {
  const lab = {};
  CAPTEURS.forEach(c => {
    const base = c.cle === "mouvement" ? 0 : c.base + decalage;
    lab[c.cle] = { base, valeur: base, hist: [] };
  });
  return lab;
}
const LABS = { lab1: nouveauLab(0), lab2: nouveauLab(3) };
let labActif = "lab1";

// Références DOM
const grid = document.getElementById("grid");
const sidebar = document.getElementById("sidebar");
const cartes = {};

/* ------- Créer les 4 cartes ------- */
function creerCartes() {
  CAPTEURS.forEach(c => {
    const carte = document.createElement("article");
    carte.className = "card";
    carte.innerHTML = `
      <div class="card-head">
        <span>${c.nom} <span class="card-unit">(${c.unite})</span></span>
        ${c.cle === "mouvement" ? '<span class="led"><span class="dot"></span><span class="led-txt">Non détecté</span></span>' : ""}
      </div>
      <div class="card-current">--</div>
      <div class="card-stats"><span>min <b>--</b></span><span>max <b>--</b></span><span>moy <b>--</b></span></div>
      <canvas></canvas>`;
    grid.appendChild(carte);
    cartes[c.cle] = {
      carte,
      canvas: carte.querySelector("canvas"),
      courant: carte.querySelector(".card-current"),
      stats: carte.querySelector(".card-stats"),
      led: carte.querySelector(".led"),
      ledTxt: carte.querySelector(".led-txt")
    };
  });
}

/* ------- Générer la prochaine valeur d'un capteur ------- */
function generer(c, etat) {
  if (c.cle === "mouvement") {
    if (etat.valeur === 0 && Math.random() < 0.06) return 1;
    if (etat.valeur === 1 && Math.random() < 0.35) return 0;
    return etat.valeur;
  }
  // Variation douce + rappel vers la valeur de repos, bornée
  const v = etat.valeur + (Math.random() * 2 - 1) * c.step + (etat.base - etat.valeur) * 0.08;
  return Math.max(c.min, Math.min(c.max, v));
}

/* ------- Dessiner une courbe ------- */
function dessiner(c, ref) {
  const data = LABS[labActif][c.cle].hist;
  if (data.length < 1) return;

  const ctx = ref.canvas.getContext("2d");
  const dpr = window.devicePixelRatio || 1;
  const L = ref.canvas.clientWidth, H = ref.canvas.clientHeight;
  if (!L || !H) return;
  ref.canvas.width = L * dpr;
  ref.canvas.height = H * dpr;
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, L, H);

  // Échelle verticale avec marge
  let vMin = Math.min(...data), vMax = Math.max(...data);
  if (vMin === vMax) { vMin--; vMax++; }
  const m = (vMax - vMin) * 0.15;
  vMin -= m; vMax += m;

  const pad = 8, lU = L - pad * 2, hU = H - pad * 2;
  const x = i => pad + (i / (NB_POINTS - 1)) * lU;
  const y = v => pad + hU - ((v - vMin) / (vMax - vMin)) * hU;

  ctx.strokeStyle = c.seuil(data[data.length - 1]) ? "#d93025" : "#2b7de9";
  ctx.lineWidth = 2;
  ctx.lineJoin = "round";
  ctx.beginPath();
  const off = NB_POINTS - data.length;
  ctx.moveTo(x(off), y(data[0]));
  for (let i = 1; i < data.length; i++) {
    if (c.escalier) ctx.lineTo(x(off + i), y(data[i - 1]));
    ctx.lineTo(x(off + i), y(data[i]));
  }
  ctx.stroke();
}

/* ------- Mettre à jour valeurs + stats + dessin ------- */
function rafraichir() {
  CAPTEURS.forEach(c => {
    const etat = LABS[labActif][c.cle];
    const ref = cartes[c.cle];

    ref.courant.textContent = etat.valeur.toFixed(c.dec);
    ref.carte.classList.toggle("alert", c.seuil(etat.valeur));

    const h = etat.hist;
    const b = ref.stats.querySelectorAll("b");
    b[0].textContent = Math.min(...h).toFixed(c.dec);
    b[1].textContent = Math.max(...h).toFixed(c.dec);
    b[2].textContent = (h.reduce((a, v) => a + v, 0) / h.length).toFixed(c.dec);

    if (ref.led) {
      ref.led.classList.toggle("on", etat.valeur >= 1);
      ref.ledTxt.textContent = etat.valeur >= 1 ? "Détecté" : "Non détecté";
    }
    dessiner(c, ref);
  });
}

/* ------- Boucle : simuler puis afficher ------- */
function tick() {
  CAPTEURS.forEach(c => {
    const etat = LABS[labActif][c.cle];
    etat.valeur = generer(c, etat);
    etat.hist.push(etat.valeur);
    if (etat.hist.length > NB_POINTS) etat.hist.shift();
  });
  rafraichir();
}

/* ------- Changer de lab ------- */
function changerLab(nom) {
  labActif = nom;
  document.querySelectorAll(".tab").forEach(t => t.classList.toggle("active", t.dataset.lab === nom));
  Object.values(cartes).forEach(ref => {
    ref.carte.classList.remove("appear");
    void ref.carte.offsetWidth;   // relance l'animation
    ref.carte.classList.add("appear");
  });
  rafraichir();
  localStorage.setItem("lab", nom);
}
document.querySelectorAll(".tab").forEach(t => t.onclick = () => changerLab(t.dataset.lab));

/* ------- Redimensionner la sidebar ------- */
let drag = false, x0 = 0, w0 = 0;
const resizer = document.getElementById("resizer");

resizer.onmousedown = e => {
  drag = true; x0 = e.clientX; w0 = sidebar.offsetWidth;
  resizer.classList.add("dragging");
  document.body.style.cursor = "col-resize";
};
document.onmousemove = e => {
  if (!drag) return;
  sidebar.style.width = Math.max(200, Math.min(500, w0 + e.clientX - x0)) + "px";
};
document.onmouseup = () => {
  if (!drag) return;
  drag = false;
  resizer.classList.remove("dragging");
  document.body.style.cursor = "";
  localStorage.setItem("largeur", parseInt(sidebar.style.width));
};

/* ------- Masquer / afficher la sidebar ------- */
document.getElementById("btn-sidebar").onclick = () => {
  sidebar.classList.toggle("hidden");
  localStorage.setItem("masquee", sidebar.classList.contains("hidden") ? "1" : "0");
  setTimeout(rafraichir, 300);
};

/* ------- Démarrage ------- */
function init() {
  sidebar.style.width = (localStorage.getItem("largeur") || 260) + "px";
  if (localStorage.getItem("masquee") === "1") sidebar.classList.add("hidden");
  labActif = localStorage.getItem("lab") || "lab1";

  creerCartes();
  document.querySelectorAll(".tab").forEach(t => t.classList.toggle("active", t.dataset.lab === labActif));

  // Historique plat de départ
  CAPTEURS.forEach(c => {
    const etat = LABS[labActif][c.cle];
    etat.hist = Array(NB_POINTS).fill(etat.valeur);
  });

  rafraichir();
  setInterval(tick, 1000);      // mise à jour chaque seconde
  window.onresize = rafraichir;
}

init();
