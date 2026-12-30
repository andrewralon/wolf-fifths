// SPDX-License-Identifier: MPL-2.0
// Keeps the app's files in the browser, so that it opens without a network. tools/build_web.sh fills in the two
// constants. A new version is fetched whole beside the old one, then takes its place (main.ts, keepOffline).

interface Extendable extends Event { waitUntil(p: Promise<unknown>): void }
interface Fetching extends Extendable { readonly request: Request; respondWith(r: Promise<Response>): void }
declare function skipWaiting(): Promise<void>;
declare const clients: { claim(): Promise<void> };

const VERSION = "wolf-fifths-app-@VERSION@";
const FILES = "@FILES@".split(" ");

addEventListener("install", (e) => {
  (e as Extendable).waitUntil(caches.open(VERSION)
    .then((c) => c.addAll(FILES.map((f) => new Request(f, { cache: "reload" }))))
    .then(() => skipWaiting()));
});
addEventListener("activate", (e) => {
  (e as Extendable).waitUntil(caches.keys()
    .then((keys) => Promise.all(keys.filter((k) => k.startsWith("wolf-fifths-app-") && k !== VERSION).map((k) => caches.delete(k))))
    .then(() => clients.claim()));
});
addEventListener("fetch", (e) => {
  const { request, respondWith } = e as Fetching;
  if (request.method === "GET")
    respondWith.call(e, caches.open(VERSION).then((c) => c.match(request, { ignoreSearch: true })).then((r) => r ?? fetch(request)));
});
