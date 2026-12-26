"use strict";

const GAME_TITLE = "Cold Shoulder";
const BOARD_SIZES = [3, 4];
const DEFAULT_SIZE = 4;
const STORAGE_KEY = "coldshoulder.settings.v1";

// Preset digit pools (copies of each colour; the board has size * size cells). Every preset can fill its board.
const PROFILES = {
  3: ["3,3,2,1", "4,2,2,1", "3,2,2,1,1", "3,3,1,1,1", "2,2,2,2,1", "2,2,2,1,1,1", "4,2,1,1,1", "3,2,1,1,1,1", "4,1,1,1,1,1"],
  4: ["3,3,3,3,2,2", "4,4,4,4", "4,4,4,2,2", "4,3,3,3,3", "3,3,3,3,3,1", "3,3,3,2,2,2,1", "3,3,2,2,2,2,2", "2,2,2,2,2,2,2,2"],
};
const DEFAULT_POOL = { 3: "3,3,2,1", 4: "3,3,3,3,2,2" };
const RANDOM_COLOUR_CHOICES = [4, 5, 6, 7, 8];
const MAX_COLOURS = 9;

// Okabe-Ito colours for the colours with the most copies; the (at most two) smallest colours are greys.
const BRIGHT_COLOURS = [
  { name: "orange", fill: "#E69F00" },
  { name: "sky blue", fill: "#56B4E9" },
  { name: "green", fill: "#009E73" },
  { name: "pink", fill: "#CC79A7" },
  { name: "red", fill: "#D55E00" },
  { name: "yellow", fill: "#F0E442" },
  { name: "blue", fill: "#0072B2" },
];
const GREY_COLOURS = [
  { name: "light grey", fill: "#d3d8dc" },
  { name: "dark grey", fill: "#626b73" },
];

const DEFAULT_SETTINGS = {
  size: DEFAULT_SIZE,
  mode: "pool", // "pool" (known pool of digits) or "random" (every digit a fresh uniform draw)
  pool: DEFAULT_POOL[DEFAULT_SIZE],
  colours: 6, // number of colours in the fully random version
  opponent: "clever", // "clever", "random" or "human" (pass and play)
  first: "me", // "me", "opp" or "alternate"
  numbers: false,
  hints: true,
};

const AI_THINK_MS = 650;
const EXACT_EMPTIES = 8; // the clever opponent solves positions with at most this many empty cells exactly
const SAMPLE_PLAYOUTS = 24000; // and above that picks the cell with the best score over this many random playouts
