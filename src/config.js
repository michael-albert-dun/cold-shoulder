"use strict";

const GAME_TITLE = "Cold Shoulder";
const BOARD_SIZES = [3, 4];
const DEFAULT_SIZE = 4;
const STORAGE_KEY = "coldshoulder.settings.v2";

// Preset digit pools (copies of each colour; the board has size * size cells). Every preset can fill its board.
// A pool may be bigger than the board, like the default four of each of six colours.
const PROFILES = {
  3: ["3,3,2,1", "4,2,2,1", "3,2,2,1,1", "3,3,1,1,1", "2,2,2,2,1", "2,2,2,1,1,1", "4,2,1,1,1", "3,2,1,1,1,1", "4,1,1,1,1,1"],
  4: ["4,4,4,4,4,4", "3,3,3,3,2,2", "4,4,4,4", "4,4,4,2,2", "4,3,3,3,3", "3,3,3,3,3,1", "3,3,3,2,2,2,1", "3,3,2,2,2,2,2", "2,2,2,2,2,2,2,2"],
};
const DEFAULT_POOL = { 3: "3,3,2,1", 4: "4,4,4,4,4,4" };
const RANDOM_COLOUR_CHOICES = [4, 5, 6, 7, 8];
const MAX_COLOURS = 9;

// Six colours chosen to stay apart under simulated deuteranopia, protanopia and tritanopia (smallest pairwise
// CIEDE2000 difference about 22, against about 12 for the best six of Okabe-Ito). The extras are only for pools or
// fully random games with more than six colours, where some pairs are harder to tell apart: use the numbers there.
const TILE_COLOURS = [
  { name: "coral", fill: "#EE6677" },
  { name: "sky blue", fill: "#66CCEE" },
  { name: "yellow", fill: "#F0E442" },
  { name: "purple", fill: "#785EF0" },
  { name: "brown", fill: "#8C510A" },
  { name: "navy", fill: "#332288" },
  { name: "light grey", fill: "#d3d8dc" },
  { name: "dark grey", fill: "#626b73" },
  { name: "green", fill: "#117733" },
];

const DEFAULT_SETTINGS = {
  size: DEFAULT_SIZE,
  mode: "pool", // "pool" (known pool of digits) or "random" (every digit a fresh uniform draw)
  pool: DEFAULT_POOL[DEFAULT_SIZE],
  colours: 6, // number of colours in the fully random version
  opponent: "clever", // "clever", "random" or "human" (pass and play)
  first: "me", // "me", "opp" or "alternate"
  deal: "one", // "one" (the mover is dealt a tile) or "three" (the mover picks from a row of three)
  ahead: 0, // how many tiles after the current one both players can see: 0, 1 or 2
  numbers: false,
  hints: true,
  prompts: false, // text beside the drawn tile saying whose move it is
};

const AI_THINK_MS = 650;
const AI_SHOW_CHOICE_MS = 450; // how long the computer's chosen tile is marked before it is placed
const CHOICE_PLAYOUTS = 20000;
const CHOICE_EXACT_EMPTIES = 8;
const EXACT_EMPTIES = 8; // the clever opponent solves positions with at most this many empty cells exactly
const SAMPLE_PLAYOUTS = 24000; // and above that picks the cell with the best score over this many random playouts
