// Only the Excel API surface used by this project. This does NOT replace tenant editor validation.
declare namespace ExcelScript {
  enum SheetVisibility { hidden }
  enum ClearApplyTo { contents }
  interface Workbook { getWorksheet(name:string):Worksheet|undefined; addWorksheet(name:string):Worksheet; getTable(name:string):Table|undefined; }
  interface Worksheet { getRange(address:string):Range; getRangeByIndexes(row:number,col:number,rows:number,cols:number):Range; getUsedRange(valuesOnly?:boolean):Range|undefined; setVisibility(v:SheetVisibility):void; addTable(range:Range,headers:boolean):Table; getFreezePanes():{freezeRows(rows:number):void}; }
  interface Range { getResizedRange(deltaRows:number,deltaColumns:number):Range; getRowCount():number; getUsedRange(valuesOnly?:boolean):Range|undefined; getValues():(string|number|boolean)[][]; getText():string; setNumberFormat(format:string):void; setValues(values:(string|number|boolean)[][]):void; setValue(value:string|number|boolean):void; clear(applyTo:ClearApplyTo):void; }
  interface Table { delete():void; setName(name:string):void; getHeaderRowRange():Range; getRowCount():number; getRangeBetweenHeaderAndTotal():Range; }
}
