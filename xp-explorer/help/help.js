// LunaticOS Help and Support: the pages' "Pick a task" links. They open
// Control Panel items with XP's shell (the pages are trusted: the iframe of
// helpctr.hta has application="yes").
function run(item) {
  try {
    new ActiveXObject('Shell.Application').ShellExecute('control.exe', item, '', 'open', 1);
  } catch (e) {
    alert('This task could not be started.');
  }
  return false;
}
