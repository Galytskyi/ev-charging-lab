"use strict";

/*
 * The start of the page.
 *
 * It fills the top bar (the version of the service, the switch of the
 * role, the field of the administrator token) and shows the screen of the
 * role. Users and roles do not exist yet, so the switch picks only the
 * view of the page: administrator, operator or driver. It opens nothing;
 * every request still carries the administrator token, and the service
 * checks each one. The role chosen is kept in the sessionStorage of the
 * tab, so a reload of the tab shows the same screen.
 *
 * The version comes from GET /health of the service, through service.js
 * like every other request: {"status":"ok","version":"0.5.0"}. When the
 * service does not answer, or answers something else, the top bar says the
 * version is unknown.
 *
 * The texts of the page are loaded first, from locales/ by i18n.js, and
 * every text below is taken by its key. Then console.js builds the
 * developer menu and console, which show every request of the page.
 *
 * The language of the texts is the one languages.js picks: the choice of
 * the user while the administrator allows it, else the default language
 * of the service. The switch of the language in the top bar lists the
 * allowed languages. The setting is read at the start and again when the
 * token is typed, when the tab is visible again and when the service is
 * back; a new language puts the new texts everywhere at once: the top
 * bar, the band, the console and the screen, which is built anew.
 *
 * While the service does not answer, a band at the top of the page says
 * so; service.js tells when the connection is lost and when it is back.
 * Once it is back the version is read again, as a restarted service may
 * be of another version.
 */

import { setUpConsole, translateConsole } from "./console.js";
import { showDriverMap } from "./driver.js";
import { applyTexts, loadTexts, t } from "./i18n.js";
import {
  languageName,
  languagesToPick,
  languageToShow,
  onLanguageSettings,
  readLanguageSettings,
  showLanguagesSection,
  storeChosenLanguage,
} from "./languages.js";
import { showOperatorStations } from "./operator.js";
import { checkHealth, isConnected, onConnectionChange, readToken, storeToken } from "./service.js";
import { showStationsScreen } from "./stations.js";
import { createElement } from "./ui.js";

// =============================================================================
// Top bar
// =============================================================================

// The token field shows the token kept in the tab, and keeps every change
// of it at once, so a reload of the tab finds it again.
function setUpTokenField()
{
  const field = document.getElementById("token");
  field.value = readToken();
  field.addEventListener("input", () => storeToken(field.value.trim()));
}

async function showVersion()
{
  const versionElement = document.getElementById("version");
  const health = await checkHealth();
  versionElement.textContent = health.ok ? health.version : t("topBar.versionUnknown");
  versionElement.classList.toggle("error", !health.ok);
}

// =============================================================================
// Band "no connection"
// =============================================================================

// The text goes in when the band is shown, so a screen reader reads the
// alert once, and the band is empty while hidden. The band starts as the
// requests made so far left it: the texts are read before it is set up.
function showConnection(connected)
{
  const banner = document.getElementById("connection-banner");
  banner.textContent = connected ? "" : t("connection.lost");
  banner.hidden = connected;
}

function setUpConnectionBanner()
{
  showConnection(isConnected());
  onConnectionChange((connected) =>
  {
    showConnection(connected);
    if (connected)
    {
      showVersion();
      readLanguageSettings();
    }
  });
}

// =============================================================================
// Screens
// =============================================================================

// The screen of each role: a function that fills the element of the
// screen. It may answer a function that leaves the screen, called before
// another screen is shown: it stops what the screen watches.
const SCREENS = {
  admin: showAdministratorScreen,
  operator: showOperatorScreen,
  driver: showDriverScreen,
};

// The role shown when the tab has none kept, or keeps one that is gone.
const DEFAULT_ROLE = "admin";

// The key of the role in the sessionStorage of the tab.
const ROLE_STORAGE_KEY = "evc.role";

// The function that leaves the screen shown now, or null.
let leaveScreen = null;

// The administrator screen: its title, the stations of stations.js, then
// the languages of languages.js.
function showAdministratorScreen(screen)
{
  screen.append(createElement("h1", { text: t("screen.admin.title") }));
  const leaveStations = showStationsScreen(screen);
  const leaveLanguages = showLanguagesSection(screen);
  return () =>
  {
    leaveStations();
    leaveLanguages();
  };
}

// The operator screen: its title, then the stations of operator.js.
function showOperatorScreen(screen)
{
  screen.append(createElement("h1", { text: t("screen.operator.title") }));
  return showOperatorStations(screen);
}

// The driver screen: its title, then the map of driver.js.
function showDriverScreen(screen)
{
  screen.append(createElement("h1", { text: t("screen.driver.title") }));
  return showDriverMap(screen);
}

function showScreen(role)
{
  if (leaveScreen !== null)
  {
    leaveScreen();
    leaveScreen = null;
  }
  const screen = document.getElementById("screen");
  screen.replaceChildren();
  leaveScreen = SCREENS[role](screen) || null;
}

function readRole()
{
  try
  {
    const role = sessionStorage.getItem(ROLE_STORAGE_KEY);
    return role !== null && Object.prototype.hasOwnProperty.call(SCREENS, role) ? role : DEFAULT_ROLE;
  }
  catch (error)
  {
    // Blocked storage means no role is remembered: the default is shown.
    return DEFAULT_ROLE;
  }
}

function storeRole(role)
{
  try
  {
    sessionStorage.setItem(ROLE_STORAGE_KEY, role);
  }
  catch (error)
  {
    // Blocked storage only means a reload shows the default role again.
  }
}

// The switch of the role in the top bar: it shows the role of the tab, and
// a new choice shows the screen of that role at once.
function setUpRoleSwitch()
{
  const field = document.getElementById("role");
  const role = readRole();
  field.value = role;
  field.addEventListener("change", () =>
  {
    storeRole(field.value);
    showScreen(field.value);
  });
  return role;
}

// =============================================================================
// Language
// =============================================================================

// The language whose texts the page shows now.
let shownLanguage = null;

// The changes of the language run one after another, each on the setting
// and the choice as they are when it runs, so the page ends in the latest.
let languageWork = Promise.resolve();

// Lists the languages the user may pick, each by its own name, with the
// one shown now selected.
function fillLanguageSwitch()
{
  const field = document.getElementById("language");
  const options = languagesToPick(shownLanguage).map((code) => createElement("option", {
    text: languageName(code),
    attributes: { value: code, lang: code },
  }));
  field.replaceChildren(...options);
  field.value = shownLanguage;
}

// Puts the texts of the language loaded now everywhere on the page. The
// screen is built anew, as a change of the role builds it.
function translatePage()
{
  applyTexts();
  document.title = t("app.name");
  translateConsole();
  showConnection(isConnected());
  showVersion();
  showScreen(document.getElementById("role").value);
}

// Shows the language languages.js picks now, when it is another one, and
// lists the languages that may be picked.
function followLanguage()
{
  languageWork = languageWork.then(async () =>
  {
    const language = languageToShow();
    if (language !== shownLanguage)
    {
      await loadTexts(language);
      shownLanguage = language;
      translatePage();
    }
    fillLanguageSwitch();
  });
  return languageWork;
}

function setUpLanguageSwitch()
{
  fillLanguageSwitch();
  document.getElementById("language").addEventListener("change", (event) =>
  {
    storeChosenLanguage(event.target.value);
    followLanguage();
  });
  onLanguageSettings(followLanguage);

  // The setting of the administrator may change at any time; it is read
  // again when a token is typed and when the tab is visible again.
  document.getElementById("token").addEventListener("change", () => readLanguageSettings());
  document.addEventListener("visibilitychange", () =>
  {
    if (document.visibilityState === "visible")
    {
      readLanguageSettings();
    }
  });
}

// =============================================================================
// Start
// =============================================================================

async function start()
{
  setUpTokenField();
  await readLanguageSettings();
  shownLanguage = languageToShow();
  await loadTexts(shownLanguage);
  applyTexts();
  document.title = t("app.name");
  setUpConsole();
  setUpConnectionBanner();
  setUpLanguageSwitch();
  showScreen(setUpRoleSwitch());
  showVersion();
}

start();
