// Checks that the admin page puts the same programs around the code of effects as the game does.
//   node test/effects.mjs ../app/src/main/cpp
import fs from 'node:fs';
import vm from 'node:vm';
const app = process.argv[2], page = vm.createContext({});
const parts = vm.runInContext(fs.readFileSync(new URL('../web/effects.js', import.meta.url), 'utf8') + ';JSON.stringify(Fx.parts)', page), mine = JSON.parse(parts);
const live = fs.readFileSync(app + '/render/live_effects.cpp', 'utf8'), old = fs.readFileSync(app + '/render/effects.cpp', 'utf8');
const raw = (text, name) => new RegExp(name + '\\[\\] = R"(?:GLSL)?\\(([\\s\\S]*?)\\)(?:GLSL)?";').exec(text)?.[1];
let bad = 0;
for (const [key, name, text] of [['TOOLS', 'kTools', live], ['PAINT_HEAD', 'kPaintHead', live], ['PAINT_MAIN', 'kPaintMain', live], ['PAINT_VERTEX', 'kPaintVertex', live], ['SPARK_HEAD', 'kSparkHead', live], ['SPARK_TOOLS', 'kSparkTools', live], ['SPARK_MAIN', 'kSparkMain', live], ['SPARK_LOOK', 'kSparkFragment', old]]) if (mine[key] !== raw(text, name)) { bad++; console.log('DIFFERENT: ' + key); }
console.log(bad ? bad + ' FAILED' : 'effects: the page and the game agree'); process.exit(bad ? 1 : 0);
