// The buttons of the status bar of the tasks of .vscode/tasks.json: the menu of the lint, which waits for the other tasks and runs one of the
// lint tasks, and the popups of the problems that a task found.

const lint = require('./lint');
const running = require('./running');

function activate(context) {
    // first: the buttons ask it what runs
    running.activate(context);
    lint.activate(context);
}

module.exports = { activate };
