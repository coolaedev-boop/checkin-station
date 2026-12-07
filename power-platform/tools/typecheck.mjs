// Supply an existing TypeScript module path; no project dependency is installed.
import {createRequire} from 'node:module';
import {fileURLToPath} from 'node:url';
const require=createRequire(import.meta.url);
if(!process.argv[2]) throw new Error('Usage: node tools/typecheck.mjs /absolute/path/to/typescript.js');
const ts=require(process.argv[2]);
const files=['../office-scripts/StationWorkbook.ts','../tests/office-runtime.d.ts'].map(p=>fileURLToPath(new URL(p,import.meta.url)));
const program=ts.createProgram(files,{noEmit:true,strict:true,target:ts.ScriptTarget.ES2020,lib:['lib.es2020.d.ts']});
const diagnostics=ts.getPreEmitDiagnostics(program);
for(const d of diagnostics) {
  const message=ts.flattenDiagnosticMessageText(d.messageText,'\n');
  const pos=d.file&&d.start!==undefined?d.file.getLineAndCharacterOfPosition(d.start):null;
  console.error((d.file?d.file.fileName+(pos?':'+(pos.line+1)+':'+(pos.character+1):'')+': ':'')+message);
}
if(diagnostics.length) process.exitCode=1;
else console.log('Strict TypeScript check passed (local Excel API surface; verify in tenant editor before deployment).');
