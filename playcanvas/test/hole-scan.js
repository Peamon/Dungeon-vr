import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const appRoot = path.resolve(here, '..');
const reportPath = path.join(here, 'hole-scan-report.json');
const chromeCandidates = [
    path.join(process.env['PROGRAMFILES(X86)'] || '', 'Google/Chrome/Application/chrome.exe'),
    path.join(process.env.PROGRAMFILES || '', 'Google/Chrome/Application/chrome.exe'),
    path.join(process.env.LOCALAPPDATA || '', 'Google/Chrome/Application/chrome.exe')
];
const chromePath = process.env.PLAYCANVAS_CHROME || chromeCandidates.find((candidate) => fs.existsSync(candidate));
if (!chromePath) throw new Error('Chrome introuvable. Définis PLAYCANVAS_CHROME avec le chemin de chrome.exe.');

const mimeTypes = {
    '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8',
    '.json': 'application/json; charset=utf-8', '.css': 'text/css; charset=utf-8'
};
const server = http.createServer((request, response) => {
    const pathname = decodeURIComponent(new URL(request.url, 'http://localhost').pathname);
    const filePath = path.resolve(appRoot, `.${pathname}`);
    if (!filePath.startsWith(appRoot + path.sep)) {
        response.writeHead(403).end('Forbidden');
        return;
    }
    fs.readFile(filePath, (error, data) => {
        if (error) { response.writeHead(404).end('Not found'); return; }
        response.writeHead(200, { 'Content-Type': mimeTypes[path.extname(filePath)] || 'application/octet-stream' });
        response.end(data);
    });
});

const tempProfile = fs.mkdtempSync(path.join(os.tmpdir(), 'playcanvas-hole-scan-'));
let chrome;
let devtoolsSocket;
const pending = new Map();
let nextCommandId = 0;

function send(method, params = {}) {
    const id = ++nextCommandId;
    return new Promise((resolve, reject) => {
        pending.set(id, { resolve, reject });
        devtoolsSocket.send(JSON.stringify({ id, method, params }));
    });
}

function waitForFile(filePath, timeoutMs = 15000) {
    const start = Date.now();
    return new Promise((resolve, reject) => {
        const poll = () => {
            if (fs.existsSync(filePath)) return resolve(fs.readFileSync(filePath, 'utf8'));
            if (Date.now() - start > timeoutMs) return reject(new Error('Chrome n’a pas ouvert le port DevTools.'));
            setTimeout(poll, 100);
        };
        poll();
    });
}

async function main() {
    await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
    const { port: sitePort } = server.address();
    chrome = spawn(chromePath, [
        '--headless=new', '--no-first-run', '--no-default-browser-check',
        '--enable-webgl', '--use-gl=angle', '--use-angle=swiftshader',
        '--enable-unsafe-swiftshader', '--remote-debugging-port=0',
        '--remote-allow-origins=*', `--user-data-dir=${tempProfile}`, 'about:blank'
    ], { windowsHide: true, stdio: 'ignore' });

    const activePortPath = path.join(tempProfile, 'DevToolsActivePort');
    const activePort = await waitForFile(activePortPath);
    const devtoolsPort = Number(activePort.split(/\r?\n/)[0]);
    const targetResponse = await fetch(`http://127.0.0.1:${devtoolsPort}/json/new?${encodeURIComponent(`http://127.0.0.1:${sitePort}/test/headless-holes.html`)}`, { method: 'PUT' });
    const target = await targetResponse.json();
    devtoolsSocket = new WebSocket(target.webSocketDebuggerUrl);
    await new Promise((resolve, reject) => {
        devtoolsSocket.addEventListener('open', resolve, { once: true });
        devtoolsSocket.addEventListener('error', reject, { once: true });
    });
    devtoolsSocket.addEventListener('message', (event) => {
        const message = JSON.parse(event.data);
        if (message.id && pending.has(message.id)) {
            const call = pending.get(message.id);
            pending.delete(message.id);
            if (message.error) call.reject(new Error(message.error.message));
            else call.resolve(message.result);
        } else if (message.method === 'Runtime.consoleAPICalled') {
            const line = message.params.args.map((arg) => arg.value || '').join(' ');
            if (line) process.stdout.write(`${line}\n`);
        } else if (message.method === 'Runtime.exceptionThrown') {
            process.stderr.write(`${message.params.exceptionDetails.text}\n`);
        }
    });

    await send('Runtime.enable');
    await send('Page.enable');
    const readyDeadline = Date.now() + 30000;
    while (Date.now() < readyDeadline) {
        const ready = await send('Runtime.evaluate', { expression: 'typeof window.runHoleScan === "function"', returnByValue: true });
        if (ready.result.value) break;
        await new Promise((resolve) => setTimeout(resolve, 250));
    }
    if (process.argv[2] === '--capture') {
        const report = JSON.parse(fs.readFileSync(reportPath, 'utf8'));
        const sampleIndex = Number(process.argv[3] || 0);
        const sample = report.holes.slice().sort((a, b) => b.magentaPixels - a.magentaPixels)[sampleIndex];
        if (!sample) throw new Error(`Cas de fuite ${sampleIndex} introuvable.`);
        const captured = await send('Runtime.evaluate', {
            expression: `window.renderHoleCase(${JSON.stringify(sample)})`,
            awaitPromise: true,
            returnByValue: true
        });
        if (captured.exceptionDetails) throw new Error(captured.exceptionDetails.text);
        const imageData = captured.result.value;
        const imagePath = path.join(here, 'hole-case.png');
        fs.writeFileSync(imagePath, Buffer.from(imageData.split(',')[1], 'base64'));
        process.stdout.write(`Capture du seed ${sample.seed}, pixels magenta ${sample.magentaPixels} : ${imagePath}\n`);
        return 0;
    }
    const dungeonCount = Number(process.argv[2] || 200);
    const viewsPerDungeon = Number(process.argv[3] || 16);
    const firstSeed = Number(process.argv[4] || 1996);
    const result = await send('Runtime.evaluate', {
        expression: `window.runHoleScan({dungeonCount:${dungeonCount}, viewsPerDungeon:${viewsPerDungeon}, firstSeed:${firstSeed}})`,
        awaitPromise: true,
        returnByValue: true
    });
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.text);
    const report = result.result.value;
    fs.writeFileSync(reportPath, `${JSON.stringify(report, null, 2)}\n`);

    process.stdout.write(`Vues ${report.viewsScanned} / donjons ${report.dungeonCount}\n`);
    process.stdout.write(`Vues avec fuite magenta : ${report.holes.length}\n`);
    process.stdout.write(`Graines fautives : ${report.uniqueSeeds.join(', ') || 'aucune'}\n`);
    process.stdout.write(`Rapport : ${reportPath}\n`);
    if (report.holes.length) process.stdout.write(`${JSON.stringify(report.holes.slice(0, 20), null, 2)}\n`);
    return report.holes.length ? 1 : 0;
}

try {
    const exitCode = await main();
    process.exitCode = exitCode;
} catch (error) {
    process.stderr.write(`${error.stack || error}\n`);
    process.exitCode = 1;
} finally {
    try { devtoolsSocket?.close(); } catch {}
    if (chrome && chrome.exitCode === null) {
        await new Promise((resolve) => {
            chrome.once('exit', resolve);
            chrome.kill();
        });
    }
    try { server.close(); } catch {}
    try { fs.rmSync(tempProfile, { recursive: true, force: true }); } catch {}
}
