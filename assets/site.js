const nav = document.querySelector('#nav');
const menu = document.querySelector('.menu');
const links = [...nav.querySelectorAll('a')];
const sections = links.map(link => document.querySelector(link.hash));

function setMenu(open) {
  nav.classList.toggle('open', open);
  menu.setAttribute('aria-expanded', String(open));
}
menu.addEventListener('click', () => setMenu(!nav.classList.contains('open')));
document.addEventListener('click', event => {
  if (!menu.contains(event.target)) setMenu(false);
});
document.addEventListener('keydown', event => {
  if (event.key === 'Escape' && nav.classList.contains('open')) {
    setMenu(false);
    menu.focus();
  }
});

function highlightSection() {
  const atBottom = window.innerHeight + window.scrollY >= document.documentElement.scrollHeight - 3;
  const current = atBottom ? sections.length - 1 :
    sections.reduce((active, section, index) =>
      section.getBoundingClientRect().top <= window.innerHeight * 0.32 ? index : active, 0);
  links.forEach((link, index) => {
    if (index === current) link.setAttribute('aria-current', 'location');
    else link.removeAttribute('aria-current');
  });
}
window.addEventListener('scroll', highlightSection, {passive: true});
window.addEventListener('resize', highlightSection);
highlightSection();

const views = [
  {file: 'angle', label: 'Вид в три четверти'},
  {file: 'front', label: 'Вид спереди'},
  {file: 'top', label: 'Вид сверху'}
];
const product = document.querySelector('#product');
const positions = document.querySelectorAll('[data-index]');
const viewer = document.querySelector('#viewer');
const still = document.querySelector('#still');
const photo = document.querySelector('#photo');
const film = document.querySelector('#film');
const caption = document.querySelector('#caption');
const arrows = document.querySelectorAll('[data-direction]');
let currentView = 0;
let galleryOpen = false;

function selectView(index) {
  currentView = (index + views.length) % views.length;
  const view = views[currentView];
  product.src = 'assets/' + view.file + '.webp';
  product.alt = 'Усилитель TubeBias. ' + view.label;
  positions.forEach(button => {
    button.setAttribute('aria-pressed', String(Number(button.dataset.index) === currentView));
  });
  if (galleryOpen) {
    photo.src = product.src;
    photo.alt = product.alt;
    caption.textContent = 'Рендер усилителя на четырёх EL34 · ' + view.label;
  }
}
function openViewer(mode, source, description) {
  galleryOpen = mode === 'gallery';
  film.hidden = mode !== 'video';
  still.hidden = !film.hidden;
  still.classList.toggle('chart', mode === 'chart');
  viewer.querySelectorAll('[data-direction]').forEach(button => button.hidden = !galleryOpen);
  if (galleryOpen) selectView(currentView);
  else {
    caption.textContent = description;
    if (source) {
      photo.src = source;
      photo.alt = description;
    }
  }
  viewer.showModal();
  still.scrollTo(0, 0);
  if (!film.hidden) film.play().catch(() => film.focus());
}
document.querySelector('.dismiss').addEventListener('click', () => viewer.close());
viewer.addEventListener('click', event => {
  if (event.target === viewer) viewer.close();
});
viewer.addEventListener('close', () => {
  galleryOpen = false;
  if (!film.hidden) {
    film.pause();
    film.currentTime = 0;
  }
});
document.querySelector('[data-film]').addEventListener('click', () =>
  openViewer('video', null, 'Холодный старт и три прохода калибровки · Демонстрация'));
document.querySelectorAll('#enlarge,.zoom').forEach(button =>
  button.addEventListener('click', () => openViewer('gallery')));
document.querySelectorAll('[data-photo]').forEach(button =>
  button.addEventListener('click', () =>
    openViewer(button.id === 'plot-zoom' ? 'chart' : 'photo', button.dataset.photo, button.querySelector('img').alt)));

positions.forEach(button => button.addEventListener('click', () => selectView(Number(button.dataset.index))));
arrows.forEach(button => button.addEventListener('click', () =>
  selectView(currentView + Number(button.dataset.direction))));
document.addEventListener('keydown', event => {
  if (!galleryOpen && !event.target.closest('.gallery')) return;
  if (event.key === 'ArrowLeft') selectView(currentView - 1);
  if (event.key === 'ArrowRight') selectView(currentView + 1);
});
for (const surface of [product, photo]) {
  let start;
  surface.addEventListener('touchstart', event => start = event.touches[0], {passive: true});
  surface.addEventListener('touchend', event => {
    if (!start || (surface === photo && !galleryOpen)) return;
    const dx = event.changedTouches[0].clientX - start.clientX;
    const dy = event.changedTouches[0].clientY - start.clientY;
    if (Math.abs(dx) > Math.max(45, Math.abs(dy))) selectView(currentView - Math.sign(dx));
    start = null;
  }, {passive: true});
}

const chartButtons = document.querySelectorAll('[data-chart]');
const chart = document.querySelector('#plot-zoom');
const plot = chart.querySelector('img');
const explanation = document.querySelector('#explain');
const charts = {
  curves: {alt: plot.alt, description: explanation.textContent},
  trim: {
    alt: 'Коррекция тока первой лампы в первом проходе',
    description: 'При уставке 32 мА ток первой лампы достиг 34,57 мА. За 0,6 секунды контроллер вернул его в допуск. Через полсекунды проверки ток составил 32,26 мА.'
  }
};
chartButtons.forEach(button => button.addEventListener('click', () => {
  const key = button.dataset.chart;
  chartButtons.forEach(tab => tab.setAttribute('aria-pressed', String(tab === button)));
  chart.dataset.photo = 'assets/' + key + '.svg';
  plot.src = chart.dataset.photo;
  plot.alt = charts[key].alt;
  explanation.textContent = charts[key].description;
}));
document.querySelector('#view-chart').addEventListener('click', () => chart.click());
