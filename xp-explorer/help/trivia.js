// "Did you know?" on the start page (home.htm): the one place for trivia.
// Each is HTML, one to three sentences, and true (check it before adding).
// What people need to use something goes on the page of its topic instead.
var trivia = [
  'The taskbar, the Start menu and the folder windows are the real ones of Windows XP, and the Linux windows beside them ' +
  'get the same frames and taskbar buttons. <a href="about.htm">How it is built</a>',

  'Windows NT could run programs that needed a math coprocessor on computers without one: it did the coprocessor\'s work itself. ' +
  'LunaticOS does the same for some newer instructions. <a href="processor.htm">Emulated processor instructions</a>',

  'The dog in the Search Companion is called Rover. He is older than Windows XP: he first helped people in Microsoft Bob, in 1995.',

  'Pinball is older than Windows XP too. It came with Microsoft Plus! for Windows 95, and its table, Space Cadet, is one of the ' +
  'three in the game Full Tilt! Pinball.',

  'Windows XP came out in 2001. On this desktop, programs made with .NET 11, from 2026, can run too. ' +
  '<a href="compat.htm">Programs made for another Windows</a>',

  'The balloons next to the clock are not only for Windows programs: messages from Linux programs appear in them as well.',

  'Tour Windows XP, in Accessories, brings its own player: the animated tour is a set of Flash movies from 2001 inside ' +
  'Macromedia Flash Player 5.'
];

// Starts with any of them; "Next" goes through the rest.
var shown = Math.floor(Math.random() * trivia.length);
function showTrivia() { document.getElementById('trivia').innerHTML = trivia[shown]; }
function nextTrivia() {
  shown = (shown + 1) % trivia.length;
  showTrivia();
  return false;
}
