// The prototype catalog. Its games live in a repository of their own, whose
// build stages the cards here as prototypes.json (never served) and each game
// beside its thumbnail under static/prototypes/<id>/. Without that file the
// catalog is empty and no address is a prototype's.
//
// A card with `public: true` is a demo: the Samples gallery shows it to
// everyone, so its name is in the site's search and exports. The others stay
// in the admin catalog alone. On a public card, `summary` is the sentence its
// gallery card says in place of the longer description, and `source` is where
// its code can be read.
import { readFileSync } from 'node:fs';

/** @typedef {{id: string, title: string, kind: string, players: string, description: string, public?: boolean, summary?: string, source?: string}} Prototype */

/** @param {string} [file] @returns {Prototype[]} */
export function readPrototypes(file = 'prototypes.json') {
    let text;
    try { text = readFileSync(file, 'utf8'); }
    catch (error) {
        if (/** @type {NodeJS.ErrnoException} */ (error).code === 'ENOENT') return [];
        throw error;
    }
    const cards = JSON.parse(text);
    if (!Array.isArray(cards)) throw new Error(`${file} must hold a list of prototypes`);
    for (const card of cards) {
        if (typeof card?.id !== 'string' || !/^[a-z][a-z0-9]*(?:-[a-z0-9]+)*$/.test(card.id)) {
            throw new Error(`${file}: a prototype's id must be lowercase words joined by dashes (${JSON.stringify(card?.id)})`);
        }
        for (const field of ['title', 'kind', 'players', 'description']) {
            if (typeof card[field] !== 'string') throw new Error(`${file}: prototype ${card.id} has no ${field}`);
        }
        if (card.public !== undefined && typeof card.public !== 'boolean') {
            throw new Error(`${file}: prototype ${card.id}'s public must be true or false`);
        }
        if (card.summary !== undefined && typeof card.summary !== 'string') {
            throw new Error(`${file}: prototype ${card.id}'s summary must be text`);
        }
        if (card.source !== undefined && (typeof card.source !== 'string' || !/^https:\/\/[^\s"<>]+$/.test(card.source))) {
            throw new Error(`${file}: prototype ${card.id}'s source must be an https address`);
        }
        if (card.source !== undefined && !card.public) {
            throw new Error(`${file}: prototype ${card.id} has a source and isn't public: only the gallery links to it`);
        }
    }
    return cards;
}

/** The cards the Samples gallery shows everyone. @param {string} [file] */
export function publicPrototypes(file = 'prototypes.json') {
    return readPrototypes(file).filter((card) => card.public);
}

/**
 * A game's one public root, and any other spelling of its id (a retired alias
 * such as /samples/<id>/ or /<id_with_underscores>.html), which stays unserved.
 * @param {string[]} ids
 */
export function prototypePatterns(ids) {
    if (!ids.length) return { path: /(?!)/, retired: /(?!)/ };
    const words = ids.map((id) => id.split('-').join('[-_]'));
    return {
        path: new RegExp(`^/prototypes/(?:${ids.join('|')})(/.*)?$`),
        retired: new RegExp(`(?:^|[/._-])(?:${words.join('|')})(?:[/._-]|$)`, 'i'),
    };
}
