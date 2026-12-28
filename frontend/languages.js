"use strict";

/*
 * The languages of the page: which ones a user may pick, and which one the
 * user picked.
 *
 * The service holds the setting of the administrator and answers it on
 * GET /v1/languages:
 *
 *   { "available": ["en", "uk"], "allowed": ["en", "uk"], "default": "en" }
 *
 *   available  the languages that have a translation file in locales/
 *   allowed    the languages users may pick, in the order the
 *              administrator gave
 *   default    the language of a user who has picked none
 *
 * The choice of the user is kept in the localStorage of the browser, so it
 * holds in every tab and after the browser is closed. The page shows that
 * language while it is allowed; a language the administrator removed from
 * allowed gives way to the default, and the choice comes back if the
 * language is allowed again.
 *
 * The switch of the language in the top bar lists only the allowed
 * languages, each by its own name ("English", "Українська"), so a person
 * finds the language they read whatever the page shows now.
 *
 * The section "Languages" of the administrator screen, at the end of this
 * file, changes the setting with PUT /v1/languages.
 */

import { errorText, t, textLanguage } from "./i18n.js";
import { request } from "./service.js";
import { createElement } from "./ui.js";

// The language the page has of its own: its texts are complete, and it is
// shown while the setting of the service is not known.
const PAGE_LANGUAGE = "en";

// The key of the choice of the user in the localStorage of the browser.
const LANGUAGE_STORAGE_KEY = "evc.language";

// The setting of the service as read last, or null while it is not read.
let settings = null;

// Each read gets a number, so an answer that comes after a newer one does
// not replace it.
let readNumber = 0;

// The functions called with the new setting after every read.
const listeners = [];

// =============================================================================
// Setting of the service
// =============================================================================

// Reads GET /v1/languages and tells the listeners. Answers the reply of
// service.js; a reply that is not a setting leaves the one read before.
export async function readLanguageSettings()
{
  const number = ++readNumber;
  const reply = await request("GET", "/v1/languages");
  if (number === readNumber && reply.ok && isSettings(reply.body))
  {
    takeLanguageSettings(reply.body);
  }
  return reply;
}

// Keeps a setting the service answered, also the answer of a PUT, and
// tells the listeners.
export function takeLanguageSettings(body)
{
  settings = { available: body.available, allowed: body.allowed, default: body.default };
  for (const listener of listeners)
  {
    listener(settings);
  }
}

// The setting read last, or null.
export function languageSettings()
{
  return settings;
}

export function onLanguageSettings(listener)
{
  listeners.push(listener);
}

function isSettings(body)
{
  const isCodeList = (list) => Array.isArray(list) && list.every((code) => typeof code === "string");
  return body !== null && typeof body === "object" && isCodeList(body.available) && isCodeList(body.allowed)
         && typeof body.default === "string";
}

// =============================================================================
// Choice of the user
// =============================================================================

// The code of a language: two small Latin letters of ISO 639-1, as the
// names of the translation files. Anything else kept in the storage is
// not a choice.
const LANGUAGE_CODE = /^[a-z]{2}$/;

function readChosenLanguage()
{
  try
  {
    const code = localStorage.getItem(LANGUAGE_STORAGE_KEY);
    return code !== null && LANGUAGE_CODE.test(code) ? code : null;
  }
  catch (error)
  {
    // Blocked storage means no choice is remembered.
    return null;
  }
}

export function storeChosenLanguage(code)
{
  try
  {
    localStorage.setItem(LANGUAGE_STORAGE_KEY, code);
  }
  catch (error)
  {
    // Blocked storage only means the next visit starts with the default.
  }
}

// The language the page shows: the choice of the user while it is allowed,
// else the default. While the setting is not read, the choice of the user
// is shown, or the language of the page when there is none.
export function languageToShow()
{
  const chosen = readChosenLanguage();
  if (settings === null)
  {
    return chosen !== null ? chosen : PAGE_LANGUAGE;
  }
  if (chosen !== null && settings.allowed.includes(chosen))
  {
    return chosen;
  }
  return settings.default;
}

// The languages the switch lists: the allowed ones, or only the language
// shown while the setting is not read.
export function languagesToPick(shown)
{
  if (settings === null || settings.allowed.length === 0)
  {
    return [shown];
  }
  return settings.allowed;
}

// =============================================================================
// Names of languages
// =============================================================================

// The name of a language in the language inLanguage, from the browser:
// languageName("uk", "uk") is "Українська", languageName("uk", "en") is
// "Ukrainian". The first letter is made capital, as a name starts in a
// list. A browser that does not know the language gives its code.
export function languageName(code, inLanguage = code)
{
  try
  {
    const name = new Intl.DisplayNames([inLanguage], { type: "language" }).of(code) || code;
    const [first = "", ...rest] = name;
    return first.toLocaleUpperCase(inLanguage) + rest.join("");
  }
  catch (error)
  {
    // No Intl.DisplayNames, or a code it refuses: the code is the name.
    return code;
  }
}

// =============================================================================
// Section "Languages" of the administrator screen
// =============================================================================

// The elements of the section shown now.
let section = null;

// The name of a language for the administrator: in the language of the
// page, with its code, such as "Ukrainian (uk)".
function adminLanguageName(code)
{
  return languageName(code, textLanguage()) + " (" + code + ")";
}

// One row of the table: the language, the switch "allowed for users" and
// the choice of the default language.
function languageRow(code, body)
{
  const name = adminLanguageName(code);
  const allowedBox = createElement("input", {
    attributes: { type: "checkbox", "aria-label": t("languages.allowedLabel", { language: name }) },
  });
  allowedBox.checked = body.allowed.includes(code);
  const defaultChoice = createElement("input", {
    attributes: {
      type: "radio",
      name: "default-language",
      value: code,
      "aria-label": t("languages.defaultLabel", { language: name }),
    },
  });
  defaultChoice.checked = code === body.default;
  section.rows.push({ code: code, allowedBox: allowedBox, defaultChoice: defaultChoice });
  return createElement("tr", {}, [
    createElement("td", { text: name, attributes: { lang: textLanguage() } }),
    createElement("td", {}, [allowedBox]),
    createElement("td", {}, [defaultChoice]),
  ]);
}

// Fills the table with every available language, as the setting says.
function showSetting(body)
{
  section.rows = [];
  section.order = body.allowed;
  const head = createElement("tr", {}, ["languages.column.language", "languages.column.allowed",
                                        "languages.column.default"].map((key) => createElement("th", { text: t(key) })));
  const rows = body.available.map((code) => languageRow(code, body));
  section.table.replaceChildren(createElement("thead", {}, [head]), createElement("tbody", {}, rows));
  section.saveButton.disabled = false;
}

function showNotice(text, isError)
{
  section.notice.textContent = text;
  section.notice.classList.toggle("error", isError);
}

// The setting the form holds. The languages allowed before keep their
// order; a language allowed now goes after them, in the order of the
// table. The default is the one chosen, or none, which the service
// refuses with a message that says so.
function settingOfForm()
{
  const checked = section.rows.filter((row) => row.allowedBox.checked).map((row) => row.code);
  const allowed = [...section.order.filter((code) => checked.includes(code)),
                   ...checked.filter((code) => !section.order.includes(code))];
  const chosen = section.rows.find((row) => row.defaultChoice.checked);
  return { allowed: allowed, default: chosen !== undefined ? chosen.code : "" };
}

async function readSetting()
{
  const shown = section;
  const reply = await readLanguageSettings();
  if (shown !== section)
  {
    return;
  }
  if (reply.ok)
  {
    showNotice("", false);
    showSetting(reply.body);
  }
  else
  {
    showNotice(errorText(reply.error), true);
  }
}

// Sends the setting of the form. The service checks it; an answer 200 is
// the new setting, which the switch of the top bar follows at once.
async function saveSetting()
{
  const shown = section;
  section.saveButton.disabled = true;
  const reply = await request("PUT", "/v1/languages", settingOfForm());
  if (shown !== section)
  {
    return;
  }
  section.saveButton.disabled = false;
  if (!reply.ok || !isSettings(reply.body))
  {
    showNotice(errorText(reply.error || { code: "unexpected_reply", message: "" }), true);
    return;
  }
  showSetting(reply.body);
  showNotice(t("languages.saved", {
    allowed: reply.body.allowed.map(adminLanguageName).join(", "),
    language: adminLanguageName(reply.body.default),
  }), false);
  takeLanguageSettings(reply.body);
}

// Adds the section to the element of the administrator screen and reads
// the setting. Answers the function that leaves the section.
export function showLanguagesSection(screen)
{
  const saveButton = createElement("button", { text: t("languages.save"), attributes: { type: "button" } });
  saveButton.disabled = true;
  saveButton.addEventListener("click", saveSetting);
  section = {
    table: createElement("table", { className: "stations languages__table" }),
    notice: createElement("p", { className: "stations__notice", attributes: { role: "status" } }),
    saveButton: saveButton,
    rows: [],
    order: [],
  };
  section.notice.textContent = t("languages.notRead");

  screen.append(createElement("section", { className: "languages" }, [
    createElement("h2", { text: t("languages.title") }),
    createElement("p", { className: "muted", text: t("languages.hint") }),
    createElement("div", { className: "table-scroll" }, [section.table]),
    saveButton,
    section.notice,
  ]));

  // A token typed after a 401 is used at once, as on the rest of the screen.
  const tokenField = document.getElementById("token");
  tokenField.addEventListener("change", readSetting);
  readSetting();

  return () =>
  {
    tokenField.removeEventListener("change", readSetting);
    section = null;
  };
}
