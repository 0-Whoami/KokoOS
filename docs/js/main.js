import "./components.js";

const header = document.querySelector("header");

let position = 0;
let lastScrollY = window.scrollY;
let headerHeight = header.offsetHeight;

window.addEventListener("scroll", () => {
    const currentY = window.scrollY;
    const delta = currentY - lastScrollY;

    position = Math.max(
        -headerHeight,
        Math.min(0, position - delta)
    );

    header.style.transform = `translateY(${position}px)`;
    lastScrollY = currentY;
}, { passive: true });
const ctx = document.createElement('canvas').getContext('2d', { willReadFrequently: true });

function getContrastColor(color) {
    ctx.fillStyle = color;
    ctx.fillRect(0, 0, 1, 1);
    const [r, g, b] = ctx.getImageData(0, 0, 1, 1).data;

    // YIQ formula for perceived brightness
    const yiq = (r * 299 + g * 587 + b * 114) / 1000;
    return yiq >= 128 ? '#000000' : '#ffffff';
}

class ColorTheme {
    constructor(color) {
        this.bg_color = color;
        this.color = getContrastColor(color);
    }
}

// Instantiate color themes dynamically
const featureColors = [
    new ColorTheme('aqua'),
    new ColorTheme('red'),
    new ColorTheme('yellow'),
    new ColorTheme('greenyellow'),
    new ColorTheme('blueviolet')
];

const featuresContainer = document.querySelector('.features div');
const buttons = Array.from(featuresContainer.querySelectorAll('icon-button'));
const paragraphs = Array.from(featuresContainer.querySelectorAll('p'));
function setActive(targetIndex) {
    const theme = featureColors[targetIndex];

    buttons.forEach((btn, idx) => {
        if (idx === targetIndex) {
            btn.style.backgroundColor = theme.bg_color;
            btn.style.color = theme.color;
            btn.parentElement.style.border = `1px solid ${theme.bg_color}`;
            btn.classList.add('expanded');
        } else {
            btn.style.backgroundColor = '';
            btn.style.color = '';
            btn.parentElement.style.border = '1px solid transparent';
            btn.classList.remove('expanded');
        }
    });

    paragraphs.forEach((p, idx) => {
        if (idx === targetIndex) {
            // Apply dynamic colors to the paragraph too
            p.style.backgroundColor = theme.bg_color;
            p.style.color = theme.color;
            p.classList.add('expanded_p');
        } else {
            // Reset inactive paragraphs
            p.style.backgroundColor = '';
            p.style.color = '';
            p.classList.remove('expanded_p');
        }
    });
}

// Initialize the first one open by default
if (buttons.length > 0) setActive(0);

// Helper to find which column index was interacted with
function getColumnIndex(target) {
    const btn = target.closest('icon-button');
    if (btn) return buttons.indexOf(btn);

    const p = target.closest('p');
    if (p) return paragraphs.indexOf(p);

    return -1;
}

// Event delegation for clicks
featuresContainer.addEventListener('click', (e) => {
    const index = getColumnIndex(e.target);
    if (index !== -1) setActive(index);
});

// Event delegation for hover
featuresContainer.addEventListener('mouseover', (e) => {
    const index = getColumnIndex(e.target);
    if (index !== -1) setActive(index);
});