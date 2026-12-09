'use strict';
const byId = id => document.getElementById(id);
let token = sessionStorage.getItem('laborToken') || '';
const keys = ['объем_продукции','численность_персонала','отработанные_часы','базовый_период'];
const ids = ['q','n','h','b'];
function resetSession() {
    token = '';
    sessionStorage.removeItem('laborToken');
    byId('loginBox').hidden = false;
    byId('workspace').hidden = byId('logout').hidden = true;
    byId('metrics').hidden = true;
    byId('empty').hidden = false;
    for (const id of ['saved','testCount','testRows','historyRows']) byId(id).replaceChildren();
}
async function api(path, method = 'GET', body) {
    const headers = {};
    if (token) headers.Authorization = 'Bearer ' + token;
    if (body !== undefined) headers['Content-Type'] = 'application/json';
    const res = await fetch('/api/v1.1/' + path, { method, headers, body: JSON.stringify(body) });
    const data = await res.json();
    if (!res.ok) {
        if (res.status === 401) {
            resetSession();
            throw new Error(path === 'auth/login' ? 'Проверьте логин и пароль.' : 'Сессия истекла. Войдите снова.');
        }
        throw new Error(data.error || 'Ошибка HTTP ' + res.status);
    }
    return data;
}
function job(fn) {
    return async event => {
        if (event) event.preventDefault();
        byId('message').textContent = '';
        const button = event && (event.submitter || (event.currentTarget.tagName === 'BUTTON' && event.currentTarget));
        if (button) button.disabled = true;
        try { await fn(event); } catch (e) { byId('message').textContent = e.message; }
        finally { if (button) button.disabled = false; }
    };
}
function valueOf(text) { return text.slice(text.indexOf(':') + 1).trim().replace(/(\d)\.(\d)/, '$1,$2'); }
async function history() {
    const rows = await api('works/history-individual?limit=5');
    const tbody = byId('historyRows');
    tbody.replaceChildren();
    for (const row of rows) {
        const tr = tbody.insertRow();
        for (const item of [row.datetime, row.input[keys[0]], row.input[keys[1]],
             valueOf(row.result.выработка), valueOf(row.result.рост_производительности)]) {
            tr.insertCell().textContent = item;
        }
    }
    if (!rows.length) {
        const td = tbody.insertRow().insertCell(); td.colSpan = 5; td.textContent = 'Сохранённых расчётов пока нет.';
    }
}
async function showProfile() {
    const p = await api('auth/profile');
    byId('account').textContent = p.username + ' · ' + p.role;
    byId('loginBox').hidden = true;
    byId('workspace').hidden = byId('logout').hidden = false;
    byId('testBox').hidden = !['admin','owner'].includes(p.role);
    await history();
}
byId('loginForm').onsubmit = job(async event => {
    const data = Object.fromEntries(new FormData(event.target));
    token = (await api('auth/login','POST', data)).token;
    sessionStorage.setItem('laborToken', token);
    await showProfile();
});
byId('calcForm').onsubmit = job(async () => {
    const input = Object.fromEntries(keys.map((k,i) => [k,byId(ids[i]).valueAsNumber]));
    const out = await api('works/calc-individual','POST', input);
    byId('w').textContent = valueOf(out.выработка);
    byId('t').textContent = valueOf(out.трудоемкость);
    byId('g').textContent = valueOf(out.рост_производительности);
    byId('g').className = byId('g').textContent.length > 18 ? 'long' : '';
    byId('empty').hidden = true; byId('metrics').hidden = false;
    byId('saved').textContent = 'Расчёт сохранён в истории.';
    await history();
});
byId('calcForm').oninput = () => {
    byId('metrics').hidden = true; byId('empty').hidden = false; byId('saved').textContent = '';
};
byId('logout').onclick = job(async () => { try { await api('auth/logout','POST'); } finally { resetSession(); } });
byId('reload').onclick = job(history);
byId('testBtn').onclick = job(async () => {
    const report = await api('admin/run-tests-individual');
    byId('testCount').textContent = 'Пройдено ' + report.passed + ' из ' + report.total;
    byId('testRows').replaceChildren(...report.tests.map(t => {
        const li = document.createElement('li');
        li.textContent = t.id + ' · ' + t.name + ' — ' + (t.ok ? 'OK' : 'ошибка');
        return li;
    }));
});
if (token) job(showProfile)();
