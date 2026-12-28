"use strict";

/*
 * Small helpers shared by the parts of the page.
 *
 * Text from a service (names, addresses, messages, bodies) is always put on
 * the page as text through createElement() and textContent, never as HTML,
 * so it cannot add elements or scripts to the page.
 */

// =============================================================================
// Elements
// =============================================================================

// Makes an element. options may hold:
//   className  the class of the element
//   text       its text, put in as text
//   attributes an object of attribute names and values
// children are elements or strings, added in order after the text.
export function createElement(tag, options = {}, children = [])
{
  const element = document.createElement(tag);
  if (options.className)
  {
    element.className = options.className;
  }
  if (options.text !== undefined)
  {
    element.textContent = options.text;
  }
  for (const [name, value] of Object.entries(options.attributes || {}))
  {
    element.setAttribute(name, value);
  }
  for (const child of children)
  {
    element.append(child);
  }
  return element;
}

// Removes every child of an element.
export function clearElement(element)
{
  element.replaceChildren();
}

// =============================================================================
// Text
// =============================================================================

// The length of a text in characters (code points), as a person counts
// them. text.length counts UTF-16 units, and a letter outside the basic
// plane, an emoji for one, takes two of them.
export function characterCount(text)
{
  return [...text].length;
}

// The time of day as HH:MM:SS, in the local time of the browser.
export function formatTime(date)
{
  const twoDigits = (value) => String(value).padStart(2, "0");
  return twoDigits(date.getHours()) + ":" + twoDigits(date.getMinutes()) + ":" + twoDigits(date.getSeconds());
}

// A body for reading: JSON is shown with indents, any other text as it is.
export function formatBody(text)
{
  if (text === "")
  {
    return "";
  }
  try
  {
    return JSON.stringify(JSON.parse(text), null, 2);
  }
  catch (error)
  {
    // Not JSON: the text is shown as it came.
    return text;
  }
}

// =============================================================================
// Clipboard
// =============================================================================

// Copies a text to the clipboard; answers true when it was copied. The
// clipboard of the browser works only on https or on localhost.
export async function copyText(text)
{
  try
  {
    await navigator.clipboard.writeText(text);
    return true;
  }
  catch (error)
  {
    // No clipboard here: the caller says so, and the text stays on the
    // page to be copied by hand.
    return false;
  }
}
