#ifndef WEB_UI_HPP
#define WEB_UI_HPP

#include <Arduino.h>
#include "WiFiS3.h"
#include "DiscStorage.hpp"
#include "SLinkProtocol.hpp"
#include "DiscQueue.hpp"

// Web interface for the Sony CDP-CX355 remote: the single-page HTML/JS UI
// and the paginated /discs JSON endpoint. Kept separate from main.cpp so
// application logic and presentation stay readable on their own.

// Copy `text` into `out` as a JSON string body: quotes and backslashes are
// escaped and control characters dropped, so a memo can never break the
// document. `out` needs room for 2 * strlen(text) + 1 bytes.
inline void jsonEscape(const char *text, char *out, size_t outSize)
{
  size_t n = 0;
  for (const char *p = text; *p && n + 2 < outSize; p++)
  {
    char c = *p;
    if (c == '"' || c == '\\')
      out[n++] = '\\';
    if (c >= 0x20)
      out[n++] = c;
  }
  out[n] = '\0';
}

inline void sendDiscsJsonStream(WiFiClient &client, const String &url, DiscStorage &storage)
{
  int page = 1;
  int limit = 25;

  int pageIdx = url.indexOf("page=");
  if (pageIdx >= 0)
  {
    int end = url.indexOf('&', pageIdx);
    if (end < 0)
      end = url.length();
    page = url.substring(pageIdx + 5, end).toInt();
    if (page < 1)
      page = 1;
  }

  int limitIdx = url.indexOf("limit=");
  if (limitIdx >= 0)
  {
    int end = url.indexOf('&', limitIdx);
    if (end < 0)
      end = url.length();
    limit = url.substring(limitIdx + 6, end).toInt();
    if (limit < 1 || limit > 50)
      limit = 25;
  }

  int total = storage.getMaxDiscs();
  int startIdx = (page - 1) * limit;
  int endIdx = startIdx + limit;
  if (endIdx > total)
    endIdx = total;

  // Every client.print/write is a separate command to the ESP32 modem
  // (WiFiS3 has no write buffer), so the response is assembled into a
  // buffer and written in as few pieces as possible: one for the headers,
  // one per disc, one for the trailer. Printing a row field by field cost
  // about 18 modem round trips per disc and made a 25-disc page take ~1.9 s.
  client.print(F("HTTP/1.1 200 OK\r\n"
                 "Content-Type: application/json\r\n"
                 "Connection: close\r\n"
                 "\r\n"
                 "{\"discs\":["));

  char memo[2 * sizeof(DiscInfo::memo) + 1];
  char row[96];
  for (int i = startIdx; i < endIdx; i++)
  {
    DiscInfo d = storage.readDisc(i);
    jsonEscape(d.memo, memo, sizeof(memo));
    int n = snprintf(row, sizeof(row), "%s{\"d\":%d,\"m\":\"%s\"}",
                     i == startIdx ? "" : ",", d.discNumber, memo);
    client.write((const uint8_t *)row, n);
  }

  int n = snprintf(row, sizeof(row), "],\"page\":%d,\"limit\":%d,\"total\":%d,\"hasMore\":%s}",
                   page, limit, total, endIdx < total ? "true" : "false");
  client.write((const uint8_t *)row, n);
  client.stop();
}

// GET /status: what the player last reported about itself. Polled by the
// page every few seconds to drive the now-playing banner. "title" is the
// EEPROM memo for the current disc, or "" if none. "pos" is the estimated
// elapsed time of the track in seconds, or -1 if unknown (PlaybackClock.hpp).
// "queue" lists the discs that play after the current disc, in order. An
// app that sees no "queue" field talks to older software with no queue.
inline void sendStatusJson(WiFiClient &client, const PlaybackStatus &status, int32_t elapsedSec, const DiscQueue &queue, DiscStorage &storage)
{
  static const char *names[] = {"unknown", "off", "stopped", "paused", "playing"};

  char title[2 * sizeof(DiscInfo::memo) + 1] = "";
  if (status.disc >= 1 && status.disc <= storage.getMaxDiscs())
  {
    DiscInfo d = storage.readDisc(status.disc - 1);
    jsonEscape(d.memo, title, sizeof(title));
  }

  // Two modem writes (headers, body) instead of one per field; see the note
  // in sendDiscsJsonStream. This runs every 2 s per open tab.
  client.print(F("HTTP/1.1 200 OK\r\n"
                 "Content-Type: application/json\r\n"
                 "Cache-Control: no-store\r\n"
                 "Connection: close\r\n"
                 "\r\n"));
  // At most about 125 bytes of fields, a 32-byte title, and 4 bytes for each
  // of the 20 queued discs: 240 bytes.
  char body[288];
  int n = snprintf(body, sizeof(body), "{\"state\":\"%s\",\"disc\":%u,\"track\":%u,\"len\":\"%u:%02u\",\"pos\":%ld,\"title\":\"%s\",\"queue\":[",
                   names[(int)status.state], status.disc, status.track, status.lengthMin, status.lengthSec, (long)elapsedSec, title);
  for (uint8_t i = 0; i < queue.size() && n < (int)sizeof(body); i++)
    n += snprintf(body + n, sizeof(body) - n, i == 0 ? "%u" : ",%u", queue.at(i));
  if (n < (int)sizeof(body))
    n += snprintf(body + n, sizeof(body) - n, "]}");
  if (n >= (int)sizeof(body)) // snprintf returns the untruncated length
    n = sizeof(body) - 1;
  client.write((const uint8_t *)body, n);
  client.stop();
}

inline void sendIndexHtml(WiFiClient &client, int maxDiscs)
{
  client.print(F(
      "HTTP/1.1 200 OK\r\n"
      "Content-Type: text/html\r\n"
      "Connection: close\r\n"
      "\r\n"
      "<!DOCTYPE html>"
      "<html>"
      "<head><title>Sony CDP-CX355 Remote</title>"
      "<meta name='viewport' content='width=device-width, initial-scale=1'>"
      "<meta name='color-scheme' content='dark'>"
      // Styling notes: graphite body and silver-gradient buttons echo the
      // CX355 fascia; title fields and the now-playing strip use amber
      // monospace on near-black like its fluorescent display. 16px form
      // controls stop iOS Safari zooming on focus. No images or web fonts.
      "<style>"
      "* { box-sizing: border-box; }"
      // The hidden attribute loses to a class that sets display (.row).
      "[hidden] { display: none !important; }"
      "body { font-family: -apple-system, Helvetica, Arial, sans-serif; background: #1c1e21; color: #d7d9dc; margin: 0; padding: 0 12px 76px; }"
      "header { display: flex; align-items: baseline; justify-content: space-between; padding: 16px 2px 10px; border-bottom: 1px solid #3a3d42; }"
      ".brand { font-weight: 900; letter-spacing: .2em; font-size: 22px; color: #f2f2f2; }"
      ".model { font-size: 12px; letter-spacing: .12em; text-transform: uppercase; color: #9a9ea5; }"
      ".model b { color: #d7d9dc; }"
      "section { margin: 14px 0; padding: 12px; background: #24272b; border: 1px solid #3a3d42; border-radius: 6px; }"
      "h2 { margin: 0 0 10px; font-size: 11px; font-weight: 600; letter-spacing: .14em; text-transform: uppercase; color: #9a9ea5; }"
      "button { font: 600 14px/1 -apple-system, Helvetica, Arial, sans-serif; color: #1a1a1a; background: linear-gradient(#f4f4f4, #c9ccd1); border: 1px solid #8c9097; border-radius: 4px; padding: 0 12px; min-height: 42px; }"
      "button:active { background: linear-gradient(#b9bcc1, #dcdfe3); }"
      "input, select { font: 16px ui-monospace, Menlo, monospace; color: #ffb000; background: #0f1113; border: 1px solid #3a3d42; border-radius: 4px; padding: 0 10px; min-height: 42px; }"
      "input::placeholder { color: #6b5a2a; }"
      "select { color: #d7d9dc; font-family: inherit; width: 100%; }"
      ".row { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 6px; }"
      ".row button { flex: 1 1 30%; }"
      // Disc rows are one line each: number, title, Play. Tapping the row
      // opens the shared <dialog> editor, so the input and the Save/Discover
      // buttons exist once in the page instead of once per disc.
      ".disc { display: grid; grid-template-columns: auto 1fr auto auto; gap: 10px; align-items: center; padding: 5px 0; border-top: 1px solid #3a3d42; cursor: pointer; }"
      ".disc:first-child { border-top: none; }"
      ".num { font: 600 12px ui-monospace, Menlo, monospace; letter-spacing: .06em; color: #9a9ea5; }"
      ".title { font: 16px ui-monospace, Menlo, monospace; color: #ffb000; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }"
      ".title.empty { color: #6b5a2a; }"
      ".disc button { min-height: 36px; padding: 0 14px; }"
      // Queue rows: position, disc, title, remove. They open no editor.
      ".qrow { display: grid; grid-template-columns: 2ch auto 1fr auto; gap: 10px; align-items: center; padding: 5px 0; border-top: 1px solid #3a3d42; }"
      ".qrow:first-child { border-top: none; }"
      ".qrow button { min-height: 36px; padding: 0 14px; }"
      ".hint { color: #9a9ea5; font-size: 14px; }"
      "dialog { background: #24272b; color: #d7d9dc; border: 1px solid #3a3d42; border-radius: 6px; padding: 12px; width: min(92vw, 420px); }"
      "dialog::backdrop { background: rgba(0, 0, 0, .6); }"
      "dialog input { width: 100%; }"
      "#edDisc:focus { outline: none; }"
      ".status { color: #ffb000; font: 12px ui-monospace, Menlo, monospace; letter-spacing: .06em; text-transform: none; margin-left: 8px; }"
      ".now { position: fixed; left: 0; right: 0; bottom: 0; background: #0b0c0e; border-top: 2px solid #3a3d42; color: #ffb000; font: 16px ui-monospace, Menlo, monospace; padding: 16px 14px; text-shadow: 0 0 6px rgba(255,176,0,.45); white-space: pre; overflow: hidden; text-overflow: ellipsis; }"
      ".num.playing { color: #ffb000; text-shadow: 0 0 6px rgba(255,176,0,.45); }"
      "body.busy button, body.busy select, body.busy input { pointer-events: none; opacity: 0.5; }"
      "</style></head>"
      "<body>"
      "<header><span class='brand'>SONY</span><span class='model'><b>CDP-CX355</b> &middot; Mega Storage</span></header>"

      "<section>"
      "<h2>Transport <span id='status' class='status'></span></h2>"
      "<div class='row'>"
      "<button onclick='sendCommand(\"play\")'>&#9654; Play</button>"
      "<button onclick='sendCommand(\"pause\")'>&#9646;&#9646; Pause</button>"
      "<button onclick='sendCommand(\"stop\")'>&#9632; Stop</button>"
      "<button onclick='sendCommand(\"prev\")'>&#9664;&#9664; Prev</button>"
      "<button onclick='sendCommand(\"next\")'>&#9654;&#9654; Next</button>"
      "</div>"
      "<div class='row'>"
      "<button onclick='sendCommand(\"powerOn\")'>Power On</button>"
      "<button onclick='sendCommand(\"powerOff\")'>Power Off</button>"
      "</div>"
      "</section>"

      // Discs the device plays after the current disc. Filled from /status.
      "<section>"
      "<h2>Queue</h2>"
      "<div id='queueList'></div>"
      "<div class='row' id='queueButtons' hidden>"
      "<button onclick='sendCommand(\"queuePlay\")'>&#9654;&#9654; Play Next Now</button>"
      "<button onclick='clearQueue()'>Clear</button>"
      "</div>"
      "</section>"

      "<section>"
      "<h2>Disc Collection</h2>"
      "<select id='rangeSelect' onchange='loadRange()'>"
      "<option value=''>-- Jump to Range --</option>"
      "</select>"
      "<div id='discList'></div>"
      "<div id='more' style='height:1px'></div>"
      "</section>"
      "<div id='now' class='now' hidden></div>"

      // Shared editor for whichever disc row was tapped (see openDisc). The
      // heading takes initial focus so showModal() does not focus the input
      // and raise the phone keyboard before the user has chosen what to do.
      "<dialog id='editor'>"
      "<h2 id='edDisc' tabindex='-1'></h2>"
      "<input type='text' id='edTitle' placeholder='Title (13 chars)' maxlength='13'>"
      "<div class='row'>"
      "<button onclick='saveDiscTitle()'>Save</button>"
      "<button onclick='discoverTitle()'>Discover</button>"
      "<button onclick='document.getElementById(\"editor\").close()'>Close</button>"
      "</div>"
      "</dialog>"

      "<script>"));

  // Inject device constants so the page stays in sync with DiscStorage
  client.print("const MAX_DISCS = ");
  client.print(maxDiscs);
  client.print(";const PAGE_SIZE = 25;");

  client.print(F(
      "let nextPage = 1;"
      "let loading = false;"
      "let listGen = 0;"
      "let busy = false;"

      "function lock(msg) {"
      "  if (busy) return false;"
      "  busy = true;"
      "  document.body.classList.add('busy');"
      "  document.getElementById('status').textContent = msg || 'Working...';"
      "  return true;"
      "}"

      "function unlock() {"
      "  busy = false;"
      "  document.body.classList.remove('busy');"
      "  document.getElementById('status').textContent = '';"
      "}"

      "function sendCommand(cmd) {"
      "  if (!lock('Sending...')) return;"
      "  fetch('/', {"
      "    method: 'POST',"
      "    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },"
      "    body: 'command=' + cmd"
      "  }).then(() => setTimeout(unlock, 500))"
      "  .catch(() => setTimeout(unlock, 500));"
      "}"

      "function playDisc(num) {"
      "  if (!lock('Playing disc ' + num + '...')) return;"
      "  fetch('/', {"
      "    method: 'POST',"
      "    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },"
      "    body: 'command=playDisc&disc=' + num"
      "  }).then(() => setTimeout(unlock, 500))"
      "  .catch(() => setTimeout(unlock, 500));"
      "}"

      "function pad(n) { return String(n).padStart(3, '0'); }"

      "function post(body, msg) {"
      "  if (!lock(msg)) return;"
      "  fetch('/', {"
      "    method: 'POST',"
      "    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },"
      "    body: body"
      "  }).then(() => setTimeout(unlock, 500))"
      "  .catch(() => setTimeout(unlock, 500));"
      "}"

      // Disc queue. The list on the page changes at the next status poll.
      "function queueDisc(num) { post('command=queueAdd&disc=' + num, 'Adding disc ' + num + '...'); }"
      "function removeQueued(i, num) { post('command=queueRemove&index=' + i + '&disc=' + num, 'Removing disc ' + num + '...'); }"
      "function clearQueue() { if (confirm('Remove all discs from the queue?')) sendCommand('queueClear'); }"

      // Draws the queue only when it changes. setTitle clears queueKey, so a
      // title that loads later also shows in the queue.
      "let queueKey = null;"
      "function showQueue(q) {"
      "  q = q || [];"
      "  const key = q.join(',');"
      "  if (key === queueKey) return;"
      "  queueKey = key;"
      "  const list = document.getElementById('queueList');"
      "  document.getElementById('queueButtons').hidden = !q.length;"
      "  if (!q.length) {"
      "    list.innerHTML = '<div class=\"hint\">Empty. Tap + on a disc to play it after the current disc.</div>';"
      "    return;"
      "  }"
      "  list.innerHTML = '';"
      "  q.forEach((d, i) => {"
      "    const row = document.createElement('div');"
      "    row.className = 'qrow';"
      "    row.innerHTML = '<span class=\"num\">' + (i + 1) + '</span><span class=\"num\">DISC ' + pad(d) + '</span>'"
      "      + '<span class=\"title\"></span><button type=\"button\" title=\"Remove from queue\">&#10005;</button>';"
      "    const t = document.querySelector('.disc[data-disc=\"' + d + '\"] .title');"
      "    row.querySelector('.title').textContent = t && !t.classList.contains('empty') ? t.textContent : '';"
      "    row.querySelector('button').onclick = () => removeQueued(i, d);"
      "    list.appendChild(row);"
      "  });"
      "}"

      // The editor dialog works on editDisc, the disc whose row was tapped
      "let editDisc = 0;"
      "function openDisc(num) {"
      "  editDisc = num;"
      "  const t = document.querySelector('.disc[data-disc=\"' + num + '\"] .title');"
      "  document.getElementById('edDisc').textContent = 'DISC ' + pad(num);"
      "  document.getElementById('edTitle').value = t && !t.classList.contains('empty') ? t.textContent : '';"
      "  document.getElementById('editor').showModal();"
      "}"

      "function saveDiscTitle() {"
      "  const num = editDisc;"
      "  if (!lock('Saving disc ' + num + '...')) return;"
      "  fetch('/', {"
      "    method: 'POST',"
      "    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },"
      "    body: 'command=saveDiscTitle&disc=' + num + '&title=' + encodeURIComponent(document.getElementById('edTitle').value)"
      "  }).then(() => {"
      "    refreshDisc(num);"
      "    setTimeout(unlock, 3000);"
      "  }).catch(() => setTimeout(unlock, 1000));"
      "}"

      "function discoverTitle() {"
      "  const num = editDisc;"
      "  if (!lock('Discovering disc ' + num + '...')) return;"
      "  fetch('/', {"
      "    method: 'POST',"
      "    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },"
      "    body: 'command=discoverTitle&disc=' + num"
      "  }).then(() => {"
      "    refreshDisc(num);"
      "    setTimeout(unlock, 5000);"
      "  }).catch(() => setTimeout(unlock, 2000));"
      "}"

      "function populateRangeDropdown() {"
      "  const select = document.getElementById('rangeSelect');"
      "  for (let i = 0; i < MAX_DISCS; i += PAGE_SIZE) {"
      "    const option = document.createElement('option');"
      "    option.value = (i / PAGE_SIZE + 1);"
      "    option.textContent = 'Discs ' + (i + 1) + '-' + Math.min(i + PAGE_SIZE, MAX_DISCS);"
      "    select.appendChild(option);"
      "  }"
      "}"

      // Disc list: infinite scroll. Rows are appended 25 at a time as the
      // sentinel div below the list scrolls into view, so the device never
      // serves more than one page per request while the browser keeps every
      // loaded row (300 rows is a small DOM). The dropdown clears the list
      // and restarts scrolling from the chosen range. listGen discards a
      // page that was in flight when the list was cleared.
      "function discRow(item) {"
      "  return '<div class=\"disc\" data-disc=\"' + item.d + '\" onclick=\"openDisc(' + item.d + ')\">'"
      "    + '<span class=\"num\" data-disc=\"' + item.d + '\">DISC ' + pad(item.d) + '</span>'"
      "    + '<span class=\"title\"></span>'"
      "    + '<button type=\"button\" title=\"Add to queue\" onclick=\"event.stopPropagation(); queueDisc(' + item.d + ')\">+</button>'"
      "    + '<button type=\"button\" onclick=\"event.stopPropagation(); playDisc(' + item.d + ')\">&#9654;</button>'"
      "    + '</div>';"
      "}"

      // Assign titles via the DOM so quotes in a memo can't break the markup.
      // Also refreshes the editor if it is showing this disc.
      "function setTitle(item) {"
      "  const t = document.querySelector('.disc[data-disc=\"' + item.d + '\"] .title');"
      "  if (t) {"
      "    t.textContent = item.m || '\\u2014';"
      "    t.classList.toggle('empty', !item.m);"
      "  }"
      "  if (item.d === editDisc) document.getElementById('edTitle').value = item.m;"
      "  queueKey = null;"
      "}"

      "function loadPage(page) {"
      "  const gen = listGen;"
      "  loading = true;"
      "  fetch('/discs?page=' + page + '&limit=' + PAGE_SIZE)"
      "    .then(response => response.json())"
      "    .then(data => {"
      "      if (gen !== listGen) return;"
      "      document.getElementById('discList').insertAdjacentHTML('beforeend', data.discs.map(discRow).join(''));"
      "      data.discs.forEach(setTitle);"
      "      nextPage = data.hasMore ? page + 1 : 0;"
      "    })"
      "    .catch(err => console.error('Error fetching discs:', err))"
      "    .finally(() => { loading = false; watchSentinel(); });"
      "}"

      // Fires when the sentinel enters the viewport (200px early so the next
      // page is usually there before the user reaches the bottom)
      "const observer = new IntersectionObserver(entries => {"
      "  if (entries[0].isIntersecting && nextPage && !loading) loadPage(nextPage);"
      "}, { rootMargin: '200px' });"

      // Re-arm so the observer reports the current state even if it has not
      // changed, e.g. a tall window that shows a whole page with room to spare
      "function watchSentinel() {"
      "  const more = document.getElementById('more');"
      "  observer.unobserve(more);"
      "  observer.observe(more);"
      "}"

      "function loadRange() {"
      "  const page = +document.getElementById('rangeSelect').value;"
      "  if (!page) return;"
      "  listGen++;"
      "  document.getElementById('discList').innerHTML = '';"
      "  nextPage = page;"
      "  watchSentinel();"
      "}"

      // After a Save or Discover, re-read just that disc once the bus has
      // had time to answer. page=N&limit=1 addresses exactly disc N.
      "function refreshDisc(num) {"
      "  setTimeout(() => {"
      "    fetch('/discs?page=' + num + '&limit=1')"
      "      .then(response => response.json())"
      "      .then(data => data.discs.forEach(setTitle))"
      "      .catch(() => {});"
      "  }, 3000);"
      "}"

      // Now-playing banner. State comes only from what the player reported
      // over S-Link (see /status); the page never infers it from button presses.
      // s.pos is the device's estimate of the elapsed seconds (-1 = unknown).
      // Between polls the page counts on from it while the player is playing.
      "let last = null;"
      "let lastAt = 0;"
      "function mmss(t) { return Math.floor(t / 60) + ':' + String(t % 60).padStart(2, '0'); }"
      "function showNow() {"
      "  const s = last;"
      "  const el = document.getElementById('now');"
      "  if (!s || (s.state !== 'playing' && s.state !== 'paused')) { el.hidden = true; return; }"
      "  const parts = [s.state === 'playing' ? '\\u25B6' : '\\u25AE\\u25AE'];"
      "  if (s.disc) parts.push('DISC ' + pad(s.disc));"
      "  if (s.track) {"
      "    let time = s.len;"
      "    if (s.pos >= 0) {"
      "      const len = s.len.split(':');"
      "      const total = len[0] * 60 + +len[1];"
      "      let pos = s.pos + (s.state === 'playing' ? Math.floor((Date.now() - lastAt) / 1000) : 0);"
      "      if (total && pos > total) pos = total;"
      "      time = mmss(pos) + ' / ' + s.len;"
      "    }"
      "    parts.push('TRK ' + String(s.track).padStart(2, '0') + '  ' + time);"
      "  }"
      "  if (s.title) parts.push(s.title);"
      "  el.textContent = parts.join('  ');"
      "  el.hidden = false;"
      "}"

      "function pollStatus() {"
      "  fetch('/status').then(r => r.json()).then(s => {"
      "    last = s;"
      "    lastAt = Date.now();"
      "    showNow();"
      "    showQueue(s.queue);"
      // Light up the disc label of the disc the player says is loaded
      "    const active = s.state === 'playing' || s.state === 'paused' ? s.disc : 0;"
      "    document.querySelectorAll('.num').forEach(n => n.classList.toggle('playing', +n.dataset.disc === active));"
      "  }).catch(() => {}).finally(() => setTimeout(pollStatus, 2000));"
      "}"

      "document.addEventListener('DOMContentLoaded', () => {"
      "  populateRangeDropdown();"
      "  watchSentinel();"
      "  pollStatus();"
      "  setInterval(showNow, 1000);"
      "});"
      "</script>"
      "</body></html>"));
}

#endif // WEB_UI_HPP
