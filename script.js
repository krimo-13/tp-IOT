/* Les mesures arrivent de Flask via Server-Sent Events (SSE). */
const CAPTEURS = [
  { cle: "temperature", nom: "Température", unite: "°C", dec: 1, seuil: v => v > 30 },
  { cle: "humidite", nom: "Humidité", unite: "%", dec: 1, seuil: v => v > 70 },
  { cle: "pression", nom: "Pression", unite: "hPa", dec: 1, seuil: v => v < 1000 },
  { cle: "mouvement", nom: "Mouvement", unite: "0/1", dec: 0, escalier: true, seuil: v => v >= 1 }
];
const NB_POINTS = 60;
const creerLab = () => Object.fromEntries(CAPTEURS.map(c => [c.cle, { valeur: null, hist: [] }]));
const LABS = { lab1: creerLab(), lab2: creerLab(), lab3: creerLab() };
let labActif = localStorage.getItem("lab") || "lab1";
const grid = document.getElementById("grid"), sidebar = document.getElementById("sidebar"), status = document.getElementById("connection-status"), cartes = {};

function creerCartes() {
  CAPTEURS.forEach(c => {
    const carte = document.createElement("article");
    carte.className = "card";
    carte.innerHTML = `<div class="card-head"><span>${c.nom} <span class="card-unit">(${c.unite})</span></span>${c.cle === "mouvement" ? '<span class="led"><span class="dot"></span><span class="led-txt">Non détecté</span></span>' : ""}</div><div class="card-current">--</div><div class="card-stats"><span>min <b>--</b></span><span>max <b>--</b></span><span>moy <b>--</b></span></div><canvas></canvas>`;
    grid.appendChild(carte);
    cartes[c.cle] = { carte, canvas: carte.querySelector("canvas"), courant: carte.querySelector(".card-current"), stats: carte.querySelector(".card-stats"), led: carte.querySelector(".led"), ledTxt: carte.querySelector(".led-txt") };
  });
}

function dessiner(c, ref, data) {
  if (!data.length) return;
  const ctx = ref.canvas.getContext("2d"), dpr = window.devicePixelRatio || 1, L = ref.canvas.clientWidth, H = ref.canvas.clientHeight;
  if (!L || !H) return;
  ref.canvas.width = L * dpr; ref.canvas.height = H * dpr; ctx.setTransform(dpr, 0, 0, dpr, 0, 0); ctx.clearRect(0, 0, L, H);
  let min = Math.min(...data), max = Math.max(...data);
  if (min === max) { min--; max++; }
  const marge = (max - min) * 0.15, pad = 8, w = L - 2 * pad, h = H - 2 * pad;
  min -= marge; max += marge;
  const x = i => pad + (i / (NB_POINTS - 1)) * w, y = v => pad + h - ((v - min) / (max - min)) * h;
  ctx.strokeStyle = c.seuil(data.at(-1)) ? "#d93025" : "#2b7de9"; ctx.lineWidth = 2; ctx.lineJoin = "round"; ctx.beginPath();
  const offset = NB_POINTS - data.length; ctx.moveTo(x(offset), y(data[0]));
  for (let i = 1; i < data.length; i++) { if (c.escalier) ctx.lineTo(x(offset + i), y(data[i - 1])); ctx.lineTo(x(offset + i), y(data[i])); }
  ctx.stroke();
}

function rafraichir() {
  CAPTEURS.forEach(c => {
    const etat = LABS[labActif][c.cle], ref = cartes[c.cle], h = etat.hist;
    if (etat.valeur === null) { ref.courant.textContent = "--"; return; }
    ref.courant.textContent = etat.valeur.toFixed(c.dec); ref.carte.classList.toggle("alert", c.seuil(etat.valeur));
    const b = ref.stats.querySelectorAll("b");
    b[0].textContent = Math.min(...h).toFixed(c.dec); b[1].textContent = Math.max(...h).toFixed(c.dec); b[2].textContent = (h.reduce((s, v) => s + v, 0) / h.length).toFixed(c.dec);
    if (ref.led) { ref.led.classList.toggle("on", etat.valeur >= 1); ref.ledTxt.textContent = etat.valeur ? "Détecté" : "Non détecté"; }
    dessiner(c, ref, h);
  });
}

function recevoirTelemetry(telemetry) {
  const etat = LABS[telemetry.lab]?.[telemetry.sensor];
  if (!etat) return;
  etat.valeur = Number(telemetry.value); etat.hist.push(etat.valeur);
  if (etat.hist.length > NB_POINTS) etat.hist.shift();
  if (telemetry.lab === labActif) rafraichir();
}

function connecterEvents() {
  const events = new EventSource("/events");
  events.onopen = () => { status.textContent = "Connecté"; status.className = "connection-status connected"; };
  events.onmessage = event => recevoirTelemetry(JSON.parse(event.data));
  events.onerror = () => { status.textContent = "Reconnexion…"; status.className = "connection-status disconnected"; };
}

function changerLab(nom) { labActif = nom; localStorage.setItem("lab", nom); document.querySelectorAll(".tab").forEach(t => t.classList.toggle("active", t.dataset.lab === nom)); rafraichir(); }
document.querySelectorAll(".tab").forEach(t => t.onclick = () => changerLab(t.dataset.lab));
let drag = false, x0 = 0, w0 = 0; const resizer = document.getElementById("resizer");
resizer.onmousedown = e => { drag = true; x0 = e.clientX; w0 = sidebar.offsetWidth; resizer.classList.add("dragging"); document.body.style.cursor = "col-resize"; };
document.onmousemove = e => { if (drag) sidebar.style.width = Math.max(200, Math.min(500, w0 + e.clientX - x0)) + "px"; };
document.onmouseup = () => { if (!drag) return; drag = false; resizer.classList.remove("dragging"); document.body.style.cursor = ""; localStorage.setItem("largeur", parseInt(sidebar.style.width)); };
document.getElementById("btn-sidebar").onclick = () => { sidebar.classList.toggle("hidden"); localStorage.setItem("masquee", sidebar.classList.contains("hidden") ? "1" : "0"); setTimeout(rafraichir, 300); };

function init() {
  sidebar.style.width = (localStorage.getItem("largeur") || 260) + "px";
  if (localStorage.getItem("masquee") === "1") sidebar.classList.add("hidden");
  document.querySelectorAll(".tab").forEach(t => t.classList.toggle("active", t.dataset.lab === labActif));
  creerCartes(); connecterEvents(); window.onresize = rafraichir;
}
init();
