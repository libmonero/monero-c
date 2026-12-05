// The buttons that only run a task of .vscode/tasks.json, with a spinning icon while it runs. A task that depends on others (the tests build first, the
// integration tests start the regtest network too) is busy while any of them runs, since the dependencies start before the task itself.

const { createButton } = require('./button');
const running = require('./running');

const BUILD_TESTS = 'build: monero-c (with tests)';
const BUTTONS = [
    { task: 'build: monero-c', label: 'Build', icon: 'gear', tooltip: 'build monero-c', priority: 50.6 },
    {
        task: 'tests: unit', also: [BUILD_TESTS], label: 'Unit Tests', icon: 'beaker',
        tooltip: 'build monero-c with the tests and run the unit tests', priority: 50.5,
    },
    {
        task: 'tests: integration', also: [BUILD_TESTS, 'tests: setup docker'], label: 'Integration Tests', icon: 'beaker',
        tooltip: 'start the regtest network and run the integration tests', priority: 50.4,
    },
];

function activate(context) {
    for (const { task, also = [], label, icon, tooltip, priority } of BUTTONS) {
        const own = [task, ...also];
        const show = createButton(context, priority, label);
        const command = { title: label, command: 'workbench.action.tasks.runTask', arguments: [task] };
        const render = () => {
            const busy = own.some(running.isRunning);
            show({
                text: `$(${busy ? 'sync~spin' : icon}) ${label}`,
                tooltip,
                command,
                waitsFor: busy ? undefined : running.blocker(own),
            });
        };
        running.onChange(render);
        render();
    }
}

module.exports = { activate };
