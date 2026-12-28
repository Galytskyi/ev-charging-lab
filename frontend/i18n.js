"use strict";

/*
 * The texts of the page, by key.
 *
 * Every text a person reads on the page comes from a translation file in
 * locales/, one JSON file per language:
 *
 *   { "schema_version": 1, "texts": { "app.name": "EV Charging Lab", ... } }
 *
 * English is complete; a text that another language lacks falls back to
 * English, and a key without any text is shown as the key itself, so a
 * missing text is easy to see. A text may hold names in braces, such as
 * {version}, which t() fills from its values.
 *
 * The service answers in English. An error of a reply is shown by its
 * code, in the language of the page; a code no file has a text for shows
 * the English message of the reply.
 *
 * Which language is loaded is decided by app.js and languages.js; this
 * module only reads the file of that language and of English. The files
 * are read through service.js, so they show in the developer console like
 * every other request.
 */

import { request } from "./service.js";

// The version of the translation files this module reads.
const SCHEMA_VERSION = 1;

// The language that has every text, and that the others fall back to.
const FALLBACK_LANGUAGE = "en";

let texts = {};
let fallbackTexts = {};

// The language whose texts were loaded last.
let loadedLanguage = FALLBACK_LANGUAGE;

// =============================================================================
// Loading
// =============================================================================

// Reads the texts of a language and of English. A file that cannot be read
// leaves its texts empty: the page then shows the English written in
// index.html, and the keys elsewhere.
export async function loadTexts(language = FALLBACK_LANGUAGE)
{
  fallbackTexts = await readLanguageFile(FALLBACK_LANGUAGE);
  texts = language === FALLBACK_LANGUAGE ? fallbackTexts : await readLanguageFile(language);
  loadedLanguage = language;
  document.documentElement.lang = language;
}

// The code of the language of the page, such as "uk".
export function textLanguage()
{
  return loadedLanguage;
}

async function readLanguageFile(language)
{
  const reply = await request("GET", "/ui/locales/" + language + ".json");
  const file = reply.body;
  if (!reply.ok || file === null || typeof file !== "object")
  {
    return {};
  }
  if (file.schema_version !== SCHEMA_VERSION || typeof file.texts !== "object" || file.texts === null)
  {
    console.warn("locales/" + language + ".json: schema_version " + file.schema_version + " is not "
                 + SCHEMA_VERSION + "; its texts are not used");
    return {};
  }
  return file.texts;
}

// =============================================================================
// Texts
// =============================================================================

export function hasText(key)
{
  return typeof texts[key] === "string" || typeof fallbackTexts[key] === "string";
}

// The text of a key, with each {name} in it replaced by values[name].
export function t(key, values = {})
{
  let text = texts[key];
  if (typeof text !== "string")
  {
    text = fallbackTexts[key];
  }
  if (typeof text !== "string")
  {
    return key;
  }
  return text.replace(/\{(\w+)\}/g, (whole, name) => (name in values ? String(values[name]) : whole));
}

// The text of an error of service.js, { code, message }: the translation of
// its code when there is one, else the English message of the reply. A
// translation may hold {message} where the message of the reply goes, for
// a code whose message names what was wrong, such as the field of a 400.
export function errorText(error)
{
  const key = "error." + error.code;
  if (hasText(key))
  {
    return t(key, { message: error.message });
  }
  return error.message !== "" ? error.message : error.code;
}

// Puts the texts into the elements under root that name a key:
//   data-i18n              the text of the element
//   data-i18n-placeholder  its placeholder
//   data-i18n-title        its title
// An element whose key has no text keeps what it shows.
export function applyTexts(root = document)
{
  const attributes = [
    ["data-i18n", (element, text) => (element.textContent = text)],
    ["data-i18n-placeholder", (element, text) => (element.placeholder = text)],
    ["data-i18n-title", (element, text) => (element.title = text)],
  ];
  for (const [attribute, setText] of attributes)
  {
    for (const element of root.querySelectorAll("[" + attribute + "]"))
    {
      const key = element.getAttribute(attribute);
      if (hasText(key))
      {
        setText(element, t(key));
      }
    }
  }
}
