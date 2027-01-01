// Weboberfläche der xtreme house IR Bridge: nur der gerätespezifische Teil. Design, Kopfzeile, Reiter, Sprache, Sicherung, Firmware und Neustart kommen aus xtreme-house-core (web_ui.h).
#pragma once
#include <Arduino.h>
#include <web_ui.h>   // gemeinsames Design aus xtreme-house-core

static const char XH_P_TITLE[] PROGMEM = "xtreme house IR Bridge";
static const char XH_P_HEADEXTRA[] PROGMEM = R"HTML(<link rel="icon" type="image/png" href="data:,">
)HTML";
static const char XH_P_LOGO[] PROGMEM = R"HTML(<img class="logo" alt="" src="data:image/png;base64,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">)HTML";
static const char XH_P_DEVJS[] PROGMEM = R"HTML(
function DEV_NAME(c){return "IR Bridge";}  // Name ohne eigenen Eintrag
var DEV_VIEWS=["befehle","plan","status","einst"];
var TXD={
de:{plKanal:"Befehl",befehle:"Befehle",konfig:"Konfiguration",netz:"Netzwerk",name:"Gerätename",mroom:"Raum",neuGeraet:"Neues Gerät…",neuGeraetN:"Name des Geräts",gBearb:"Gerät bearbeiten",gHint:"Gilt für alle Befehle dieses Geräts. Ohne Raum zählt der Raum der IR Bridge.",ortHint:"Name und Raum erscheinen in Home Assistant. Geräte ohne eigenen Raum bekommen diesen.",
 raumKeiner:"– kein Raum –",raumEigen:"Eigener Raum…",raumEigenPh:"Raumname eingeben",
 wlan1:"WLAN 1",wlan2:"WLAN 2",ssid:"Netzwerk (SSID)",passwort:"Passwort",gespeichertPw:"gespeichert, leer lassen zum Behalten",leerPw:"Passwort",mqtt:"MQTT-Server",host:"Adresse",port:"Port",benutzer:"Benutzer",mqttPass:"Passwort",
 setupHinweis:"Kein WLAN verbunden. Das Gerät ist im offenen Setup-Netz „XHIR-Setup“ erreichbar (ohne Passwort).",
 version:"Version",ip:"IP-Adresse",wlanStatus:"WLAN",mqttStatus:"MQTT",verbunden:"Verbunden",getrennt:"Getrennt",betrieb:"Betriebszeit",speicher:"Freier Speicher",neustartGrund:"Letzter Neustart",signal:"Signal",setupNetz:"Setup-Netz",ja:"Ja",nein:"Nein",belegt:"Gespeicherte Befehle",diode:"Sendediode",dPruef:"Sendediode prüfen",dInfo:"Die IR Bridge sendet ein Testsignal und hört mit dem eigenen Empfänger mit. Am besten ein weißes Blatt etwa 10 cm vor beide halten.",dok:"Das Signal kam am Empfänger an. Die Sendediode arbeitet.",dbad:"Es kam etwas an, aber nicht lesbar. Abstand ändern und noch einmal prüfen.",dsilent:"Kein Signal empfangen. Diode, Vorwiderstand, 5 V und Transistor prüfen.",dopen:"An D1 ist nichts angeschlossen oder die Verbindung zum Transistor ist unterbrochen.",
 anlernen:"Anlernen",lernStart:"Neuen Befehl anlernen",lernInfo:"Fernbedienung aus 5 bis 20 cm Abstand auf den Empfänger richten und die Taste kurz drücken.",lernWarte:"Warte auf ein Signal …",abbrechen:"Abbrechen",
 lernOk:"Signal empfangen",lernLang:"Das Signal ist zu lang zum Speichern. Bitte kürzer drücken.",lernZeit:"Kein Signal empfangen.",nochmal:"Noch einmal",testen:"Testen",schonDa:"Dieses Signal ist schon gespeichert als",
 geraet:"Gerät",geraete:"Geräte",befehl:"Befehl",geraetPh:"z. B. Weihnachtsbaumkerzen",befehlPh:"z. B. Power",wieOft:"Senden",senden:"Senden",gesendet:"Gesendet.",bearbeiten:"Bearbeiten",neuLernen:"Neu anlernen",ersetze:"Neues Signal für",loeschen:"Löschen",loeschFrage:"Befehl wirklich löschen? Er verschwindet auch aus Home Assistant.",
 leer:"Noch keine Befehle gespeichert.",empfangen:"Zuletzt empfangen",nieRx:"Noch nichts empfangen.",vor:"vor",unbekannt:"nicht gespeichert",roh:"Rohsignal",zeiten:"Zeiten",
 fName:"Bitte Gerät und Befehl eintragen.",fDup:"Diesen Befehl gibt es für das Gerät schon.",fDupDev:"Ein Gerät mit diesem Namen gibt es schon.",fBusy:"Gerade beschäftigt. Bitte gleich noch einmal.",fVoll:"Alle Speicherplätze sind belegt.",fSpeichern:"Speichern hat nicht geklappt. Bitte erneut versuchen.",flashKlein:"Der Speicherchip ist zu klein. Befehle lassen sich nicht speichern, nötig sind 4 MB.",importLaeuft:"Befehle werden gespeichert …",
 sicherheit:"Sicherheit",newpass:"Neues Passwort",pwHint:"Mindestens 8 Zeichen. Zum Entfernen den Knopf darunter nutzen.",setpw:"Passwort setzen",clearpw:"Passwort entfernen",pwset:"Passwort gespeichert",pwclr:"Passwort entfernt",pwKurz:"Mindestens 8 Zeichen",
 werk:"Werkseinstellungen",werkHint:"Löscht alle Einstellungen, auch WLAN und MQTT, und alle gespeicherten Befehle.",werkWarn:"Wirklich alles löschen, auch die gespeicherten Befehle? Das Gerät ist danach nur noch über sein Setup-Netz erreichbar.",
 offline:"Gerät nicht erreichbar"},
en:{plKanal:"Command",befehle:"Commands",konfig:"Configuration",netz:"Network",name:"Device name",mroom:"Room",neuGeraet:"New device…",neuGeraetN:"Device name",gBearb:"Edit device",gHint:"Applies to all commands of this device. Without a room the room of the IR Bridge is used.",ortHint:"Name and room are shown in Home Assistant. Devices without their own room get this one.",
 raumKeiner:"– no room –",raumEigen:"Custom room…",raumEigenPh:"Enter room name",
 wlan1:"Wi-Fi 1",wlan2:"Wi-Fi 2",ssid:"Network (SSID)",passwort:"Password",gespeichertPw:"saved, leave empty to keep",leerPw:"Password",mqtt:"MQTT server",host:"Address",port:"Port",benutzer:"User",mqttPass:"Password",
 setupHinweis:"No Wi-Fi connected. The device is reachable in the open setup network “XHIR-Setup” (no password).",
 version:"Version",ip:"IP address",wlanStatus:"Wi-Fi",mqttStatus:"MQTT",verbunden:"Connected",getrennt:"Disconnected",betrieb:"Uptime",speicher:"Free memory",neustartGrund:"Last restart",signal:"Signal",setupNetz:"Setup network",ja:"Yes",nein:"No",belegt:"Stored commands",diode:"Transmitter LED",dPruef:"Check transmitter LED",dInfo:"The IR Bridge sends a test signal and listens with its own receiver. It helps to hold a white sheet of paper about 10 cm in front of both.",dok:"The receiver got the signal. The transmitter LED works.",dbad:"Something was received, but it was not readable. Change the distance and check again.",dsilent:"No signal received. Check LED, resistor, 5 V and transistor.",dopen:"Nothing is connected to D1 or the connection to the transistor is broken.",
 anlernen:"Learn",lernStart:"Learn new command",lernInfo:"Point the remote at the receiver from 5 to 20 cm away and press the button briefly.",lernWarte:"Waiting for a signal …",abbrechen:"Cancel",
 lernOk:"Signal received",lernLang:"The signal is too long to store. Please press more briefly.",lernZeit:"No signal received.",nochmal:"Try again",testen:"Test",schonDa:"This signal is already stored as",
 geraet:"Device",geraete:"Devices",befehl:"Command",geraetPh:"e.g. Christmas candles",befehlPh:"e.g. Power",wieOft:"Send",senden:"Send",gesendet:"Sent.",bearbeiten:"Edit",neuLernen:"Learn again",ersetze:"New signal for",loeschen:"Delete",loeschFrage:"Really delete this command? It also disappears from Home Assistant.",
 leer:"No commands stored yet.",empfangen:"Last received",nieRx:"Nothing received yet.",vor:"ago:",unbekannt:"not stored",roh:"Raw signal",zeiten:"timings",
 fName:"Please enter device and command.",fDup:"This command already exists for the device.",fDupDev:"A device with this name already exists.",fBusy:"Busy right now. Please try again in a moment.",fVoll:"All storage slots are in use.",fSpeichern:"Saving failed. Please try again.",flashKlein:"The flash chip is too small. Commands cannot be stored, 4 MB are required.",importLaeuft:"Storing commands …",
 sicherheit:"Security",newpass:"New password",pwHint:"At least 8 characters. Use the button below to remove it.",setpw:"Set password",clearpw:"Remove password",pwset:"Password saved",pwclr:"Password removed",pwKurz:"At least 8 characters",
 werk:"Factory reset",werkHint:"Deletes all settings, including Wi-Fi and MQTT, and all stored commands.",werkWarn:"Really delete everything, including the stored commands? Afterwards the device is only reachable through its setup network.",
 offline:"Device not reachable"}
};

document.querySelector("link[rel=icon]").href=document.querySelector(".logo").src;  // das Logo nur einmal im Speicher
var D=null, roomOwn=false;
var codes=null, rev=-1, learnNo=-1, learnFor=0, editId=0, editG=0, lastDev="", last=null;
function kv(k,v){return '<div class="k">'+esc(t(k))+'</div><div class="v">'+v+'</div>';}
function bad(){toast(t("fehler"));}
function devRender(v){if(v==="befehle")renderBefehle();else renderStatus();}
function poll(id,url,ms,draw){
  var load=function(){
    api("GET",url).then(function(s){if($(id))draw(s);}).catch(function(e){
      if(e&&e.message==="HTTP 503")return;  // Update-Prüfung läuft, gleich erneut
      var b=$(id);if(b)b.innerHTML='<div class="banner">'+esc(t("offline"))+'</div>';
    });
  };
  load();setTimer(load,ms);
}

// ---------- Befehle
function byId(id){return (codes||[]).filter(function(c){return c.id===id;})[0];}
function full(c){return c.d+" "+c.c;}
function sig(o){return o.v?o.p.replace(/_/g," ")+" · "+o.v:t("roh")+" · "+o.n+" "+t("zeiten");}
function repSel(id,r){return '<select id="'+id+'">'+[1,2,3].map(function(n){return '<option value="'+n+'"'+(n===r?" selected":"")+'>'+n+'×</option>';}).join("")+'</select>';}
// Geräte aus den Befehlen: [{g,d,room}]
function devs(){
  var g={};(codes||[]).forEach(function(c){g[c.g]=g[c.g]||{g:c.g,d:c.d,room:c.room||""};});
  return Object.keys(g).map(function(k){return g[k];}).sort(function(a,b){return a.d.localeCompare(b.d,"de");});
}
function roomSel(p,cur){
  var own=cur&&ROOMS.indexOf(cur)<0;
  return '<div><label for="'+p+'Z">'+t("mroom")+'</label><select id="'+p+'Z" data-own="'+p+'O"><option value="">'+esc(t("raumKeiner"))+'</option>'+
    ROOMS.map(function(r){return '<option'+(cur===r?' selected':'')+'>'+esc(r)+'</option>';}).join("")+
    '<option value="__own"'+(own?' selected':'')+'>'+esc(t("raumEigen"))+'</option></select>'+
    '<input id="'+p+'O" maxlength="24" autocomplete="off" aria-label="'+esc(t("raumEigenPh"))+'" placeholder="'+esc(t("raumEigenPh"))+'" value="'+esc(own?cur:"")+'" style="margin-top:8px"'+(own?'':' hidden')+'></div>';
}
function roomVal(p){var v=$(p+"Z").value;return v==="__own"?$(p+"O").value.trim():v;}
function devInput(p,d){return '<div><label for="'+p+'N">'+t("neuGeraetN")+'</label><input id="'+p+'N" maxlength="32" autocomplete="off" placeholder="'+esc(t("geraetPh"))+'" value="'+esc(d)+'"></div>';}
// Vorhandenes Gerät wählen oder ein neues mit Name und Raum anlegen
function names(p,d,c){
  var l=devs(),neu=!l.some(function(x){return x.d===d;});
  return '<div'+(l.length?'':' hidden')+'><label for="'+p+'D">'+t("geraet")+'</label><select id="'+p+'D" data-new="'+p+'X">'+
    l.map(function(x){return '<option value="'+esc(x.d)+'"'+(x.d===d?" selected":"")+'>'+esc(x.d+(x.room?" · "+x.room:""))+'</option>';}).join("")+
    '<option value=""'+(neu?" selected":"")+'>'+esc(t("neuGeraet"))+'</option></select></div>'+
    '<div id="'+p+'X" class="fields" style="grid-column:1/-1"'+(neu?'':' hidden')+'>'+devInput(p,"")+roomSel(p,"")+'</div>'+
    '<div><label for="'+p+'C">'+t("befehl")+'</label><input id="'+p+'C" maxlength="32" autocomplete="off" placeholder="'+esc(t("befehlPh"))+'" value="'+esc(c)+'"></div>';
}
function devVal(p){var d=$(p+"D").value;return d?{d:d}:{d:$(p+"N").value,room:roomVal(p)};}
function body(p,o){var v=devVal(p);o.d=v.d;if(v.room!==undefined)o.room=v.room;o.c=$(p+"C").value;return o;}
function btns(b){return '<div class="btns" style="margin-top:14px">'+b.map(function(x){return '<button class="btn '+(x[2]||"")+'" type="button" data-a="'+x[0]+'"'+(x[3]?' data-id="'+x[3]+'"':"")+'>'+esc(t(x[1]))+'</button>';}).join("")+'</div>';}
function renderBefehle(){
  learnNo=-1;rev=-1;editId=0;editG=0;codes=null;
  $("view").innerHTML='<h1>'+t("befehle")+'</h1><div id="top"></div>'+
    '<div class="section"><h2>'+t("anlernen")+'</h2><div class="card" id="learn"></div></div>'+
    '<div id="list"><div class="empty">…</div></div>'+
    '<div class="section"><h2>'+t("empfangen")+'</h2><div class="card state" id="rx"></div></div>'+
    '<div class="hint" id="foot" style="margin-top:16px;text-align:center"></div>';
  poll("top","/api/state",1000,function(s){
    last=s;
    var y=s.sys;
    $("top").innerHTML=(y.ap?'<div class="banner">'+esc(t("setupHinweis"))+'</div>':"")+(s.ok?"":'<div class="banner">'+esc(t("flashKlein"))+'</div>')+(s.busy?'<div class="banner">'+esc(t("importLaeuft"))+'</div>':"");
    if(s.learn.no!==learnNo&&codes){learnNo=s.learn.no;drawLearn(s.learn);}
    if($("left")&&s.learn.left!==undefined)$("left").textContent=t("lernWarte")+" "+s.learn.left+" s";
    if(s.rev!==rev&&(!codes||!s.busy&&!editId&&!editG))loadCodes();
    drawRx(s.rx);
    $("foot").textContent=y.ip+" · v"+y.v;
  });
}
function loadCodes(){
  return api("GET","/api/codes").then(function(r){
    codes=r.codes;rev=r.rev;
    if($("list"))drawList();
    if(last&&last.learn.no!==learnNo&&$("learn")){learnNo=last.learn.no;drawLearn(last.learn);}
    if(last)drawRx(last.rx);
    if(last&&$("dupHint"))drawDup(last.learn);
  }).catch(function(){});
}
function drawRx(r){
  if(!$("rx"))return;
  if(!r){$("rx").textContent=t("nieRx");return;}
  var c=r.id&&byId(r.id),a=r.ago,z=a<60?a+" s":a<3600?Math.floor(a/60)+" min":Math.floor(a/3600)+" h";
  $("rx").innerHTML='<b style="color:var(--text)">'+esc(c?full(c):t("unbekannt"))+'</b><br>'+esc(sig(r)+" · "+t("vor")+" "+z);
}
function drawDup(l){var c=l.id&&l.id!==learnFor&&byId(l.id);$("dupHint").innerHTML=c?'<div class="banner">'+esc(t("schonDa")+" „"+full(c)+"“.")+'</div>':"";}
function drawLearn(l){
  var h,c=learnFor&&byId(learnFor);
  if(learnFor&&codes&&!c)learnFor=0;
  if(l.st==="wait"){
    h='<div class="row"><div class="spin"></div><div><h3 id="left">'+esc(t("lernWarte"))+'</h3><div class="kind">'+esc(c?t("ersetze")+" „"+full(c)+"“":"")+'</div></div></div><div class="hint">'+esc(t("lernInfo"))+'</div>'+btns([["lstop","abbrechen","sec"]]);
  }else if(l.st==="got"){
    h='<h3>'+esc(t("lernOk"))+'</h3><div class="kind">'+esc(sig(l))+'</div><div id="dupHint"></div>'+
      '<div class="fields" style="margin-top:12px">'+names("n",c?c.d:lastDev||(devs()[0]||{}).d||"",c?c.c:"")+'<div><label for="nR">'+t("wieOft")+'</label>'+repSel("nR",c?c.r:1)+'</div></div>'+
      btns([["lsave","speichern"],["ltest","testen","sec"],["lstart","nochmal","sec"]])+btns([["lstop","abbrechen","sec"]]);
  }else{
    if(l.st==="idle")learnFor=0;
    h=(l.st==="long"?'<div class="banner" style="margin-top:0">'+esc(t("lernLang"))+'</div>':l.st==="timeout"?'<div class="banner" style="margin-top:0">'+esc(t("lernZeit"))+'</div>':"")+
      '<button class="primary" type="button" data-a="lnew">'+esc(t("lernStart"))+'</button><div class="hint">'+esc(t("lernInfo"))+'</div>';
  }
  $("learn").innerHTML=h;
  if($("dupHint"))drawDup(l);
}
function line(h){return '<div style="border-top:1px solid var(--line);margin-top:14px;padding-top:14px">'+h+'</div>';}
function codeRow(c){
  if(c.id===editId)
    return line('<div class="fields">'+names("e",c.d,c.c)+'</div>'+
      btns([["esave","speichern","",c.id],["ecancel","abbrechen","sec"]])+btns([["relearn","neuLernen","sec",c.id],["del","loeschen","bad",c.id]]));
  return line('<div class="row" style="flex-wrap:wrap"><div style="flex:1 1 170px;min-width:0"><h3>'+esc(c.c)+'</h3><div class="kind">'+esc(sig(c))+'</div></div>'+
    '<div class="row" style="flex:1 1 300px;gap:8px"><div style="flex:0 0 76px"><select data-rep="'+c.id+'" aria-label="'+esc(t("wieOft"))+'">'+[1,2,3].map(function(n){return '<option value="'+n+'"'+(n===c.r?" selected":"")+'>'+n+'×</option>';}).join("")+'</select></div>'+
    '<button class="btn" type="button" style="flex:1" data-a="send" data-id="'+c.id+'">'+esc(t("senden"))+'</button>'+
    '<button class="btn sec" type="button" style="flex:1" data-a="edit" data-id="'+c.id+'">'+esc(t("bearbeiten"))+'</button></div></div>');
}
// Eine Karte je Gerät mit allen seinen Befehlen, ab zwei Geräten aufklappbar wie in den Einstellungen
var openG={};
function devCard(d,i,all){
  var fold=all.length>1,cs=codes.filter(function(c){return c.g===d.g;}),rows=cs.map(codeRow).join("");
  var name='<div style="flex:1;min-width:0"><h3 style="font-size:19px;overflow-wrap:anywhere">'+esc(d.d)+'</h3><div class="kind" style="font-weight:400">'+esc((d.room||(fold?"":t("raumKeiner")))+(fold?(d.room?" · ":"")+cs.length+" "+t(cs.length===1?"befehl":"befehle"):""))+'</div></div>';
  var form=d.g!==editG?"":'<div class="fields">'+devInput("g",d.d)+roomSel("g",d.room)+'</div><div class="hint">'+esc(t("gHint"))+'</div>'+btns([["gsave","speichern","",d.g],["ecancel","abbrechen","sec"]]);
  var btn=function(st){return '<button class="btn sec" type="button" style="'+st+'" data-a="gedit" data-id="'+d.g+'">'+esc(t("gBearb"))+'</button>';};
  if(!fold)return '<div class="card">'+(form||'<div class="row">'+name+btn("padding:10px 14px")+'</div>')+rows+'</div>';
  if(form||cs.some(function(c){return c.id===editId;}))openG[d.g]=true;
  return '<details class="card" data-g="'+d.g+'"'+(openG[d.g]?" open":"")+'><summary>'+name+'</summary>'+form+rows+(form?"":line(btn("width:100%")))+'</details>';
}
document.addEventListener("toggle",function(e){var g=e.target.dataset&&e.target.dataset.g;if(g)openG[g]=e.target.open;},true);
function drawList(){
  var l=devs();
  $("list").innerHTML=l.length?'<div class="section"><h2>'+t("geraete")+'</h2><div class="stack">'+l.map(devCard).join("")+'</div></div>':'<div class="empty">'+esc(t("leer"))+'</div>';
}
function waitSaved(n){
  return new Promise(function(ok){setTimeout(ok,400);}).then(function(){return api("GET","/api/state");}).then(function(s){return s.busy&&n?waitSaved(n-1):s;});
}
// Speichert und wartet, bis das Gerät fertig ist
function saveCode(body,url){
  if(!body.d.trim()||(!url&&!body.c.trim())){toast(t("fName"));return Promise.resolve(false);}
  return fetch(url||"/api/code",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(body)}).then(function(r){
    if(r.ok)return waitSaved(20).then(function(s){
      if(s.bad)throw 0;
      toast(t("gespeichert"));return loadCodes().then(function(){return true;});
    });
    return r.json().then(function(e){toast(t({dup:"fDup",dupdev:"fDupDev",busy:"fBusy",full:"fVoll",name:"fName"}[e.err]||"fehler"));return false;});
  }).catch(function(){toast(t("fSpeichern"));return false;});
}
function learnCmd(a){return api("POST","/api/learn?a="+a).catch(bad);}
document.addEventListener("click",function(e){
  var b=e.target.closest("button[data-a]");
  if(!b)return;
  var a=b.dataset.a,id=+b.dataset.id||0,c=byId(id);
  if(a==="lnew"){learnFor=0;learnCmd("start");}
  else if(a==="lstart")learnCmd("start");
  else if(a==="lstop"){learnFor=0;learnCmd("stop");}
  else if(a==="ltest")learnCmd("test").then(function(r){if(r)toast(t("gesendet"));});
  else if(a==="lsave"){b.disabled=true;var o=body("n",{id:learnFor,r:+$("nR").value,got:true});saveCode(o).then(function(ok){if(ok){lastDev=o.d.trim();devs().forEach(function(d){if(d.d===lastDev)openG[d.g]=true;});if($("list")&&!editId&&!editG)drawList();}b.disabled=false;});}
  else if(a==="self"){
    b.disabled=true;
    api("POST","/api/selftest").then(function(){return new Promise(function(ok){setTimeout(ok,1200);});}).then(function(){return api("GET","/api/state");})
      .then(function(s){if($("dres"))$("dres").textContent=t(s.self?"d"+s.self:"fehler");}).catch(bad).then(function(){b.disabled=false;});
  }
  else if(a==="send"){b.disabled=true;api("POST","/api/send?id="+id).then(function(){toast(t("gesendet"));}).catch(bad).then(function(){setTimeout(function(){b.disabled=false;},400);});}
  else if(a==="edit"){editId=id;editG=0;drawList();}
  else if(a==="gedit"){editG=id;editId=0;drawList();}
  else if(a==="ecancel"){editId=editG=0;drawList();}
  else if(a==="gsave"){b.disabled=true;saveCode({g:id,d:$("gN").value,room:roomVal("g")},"/api/device").then(function(ok){b.disabled=false;if(ok){editG=0;if($("list"))drawList();}});}
  else if(a==="esave"&&c)saveCode(body("e",{id:id,r:c.r})).then(function(ok){if(ok){editId=0;if($("list"))drawList();}});
  else if(a==="relearn"){editId=0;drawList();learnFor=id;learnCmd("start");window.scrollTo(0,0);}
  else if(a==="del"&&window.confirm(t("loeschFrage")))api("POST","/api/delete?id="+id).then(function(){editId=0;setTimeout(loadCodes,400);}).catch(bad);
});
document.addEventListener("change",function(e){
  var x=e.target.dataset||{};
  if(x.own){$(x.own).hidden=e.target.value!=="__own";if(!$(x.own).hidden)$(x.own).focus();}
  if(x.new)$(x.new).hidden=e.target.value!=="";
  var id=+(e.target.dataset&&e.target.dataset.rep)||0,c=byId(id);
  if(c)saveCode({id:id,d:c.d,c:c.c,r:+e.target.value}).then(function(ok){if(!ok&&$("list")&&!editId)drawList();});
});

// ---------- Status
function renderStatus(){
  $("view").innerHTML='<h1>'+t("status")+'</h1><div id="sbody"><div class="empty">…</div></div>'+
    '<div class="section"><h2>'+t("diode")+'</h2><div class="card"><button class="btn" type="button" style="width:100%" data-a="self">'+esc(t("dPruef"))+'</button><div class="hint" id="dres">'+esc(t("dInfo"))+'</div></div></div>';
  poll("sbody","/api/state",3000,function(s){
    var y=s.sys,up=y.up,h=Math.floor(up/3600),mi=Math.floor((up%3600)/60);
    $("sbody").innerHTML=(s.ok?"":'<div class="banner">'+esc(t("flashKlein"))+'</div>')+'<div class="card kv">'+
      kv("version",esc(y.v))+
      kv("wlanStatus",'<span class="dot'+(y.sta?' ok':'')+'"></span>'+esc(y.sta?y.ssid:t("getrennt")))+
      kv("ip",esc(y.ip))+kv("signal",y.sta?esc(y.rssi+" dBm"):"–")+
      kv("mqttStatus",'<span class="dot'+(y.mqtt?' ok':'')+'"></span>'+esc(t(y.mqtt?"verbunden":"getrennt")))+
      kv("setupNetz",t(y.ap?"ja":"nein"))+kv("belegt",s.cnt+" / "+s.max)+
      kv("betrieb",esc((h?h+"h ":"")+(mi?mi+"min ":"")+up%60+"s"))+
      kv("speicher",Math.round(y.heap/1024)+" KB")+kv("neustartGrund",esc(y.reset))+'</div>';
  });
}

// ---------- Einstellungen
function saveBtn(id){return '<div class="btns" style="margin-top:12px"><button class="btn" id="'+id+'" type="button">'+esc(t("speichern"))+'</button></div>';}
function devEinstCards(){
  return card(t("konfig"),'<div id="kbody"><div class="empty">…</div></div>'+saveBtn("saveK"),false)+
    card(t("netz"),'<div id="nbody"><div class="empty">…</div></div>'+saveBtn("saveN"),false)+
    card(t("sicherheit"),'<div class="fields"><div class="wide"><label for="newPw">'+esc(t("newpass"))+'</label>'+
      '<input id="newPw" type="password" autocomplete="new-password" placeholder="'+esc(t("pwHint"))+'"></div></div>'+
      '<div class="btns" style="margin-top:12px"><button class="btn" id="pwSet" type="button">'+esc(t("setpw"))+'</button><button class="btn bad" id="pwClr" type="button">'+esc(t("clearpw"))+'</button></div>'+
      '<div class="hint" style="margin-top:18px">'+esc(t("werkHint"))+'</div><div class="btns" style="margin-top:8px"><button class="btn bad" id="werk" type="button">'+esc(t("werk"))+'</button></div>',false);
}
function devEinstAfter(){
  api("GET","/api/config").then(function(c){D=c;roomOwn=false;drawKonfig();drawNetz();}).catch(function(){
    ["kbody","nbody"].forEach(function(i){if($(i))$(i).innerHTML='<div class="banner">'+esc(t("offline"))+'</div>';});
  });
}
var ROOMS=["Wohnzimmer","Schlafzimmer","Küche","Esszimmer","Bad","Gäste-WC","Flur","Treppenhaus","Büro","Labor","Kinderzimmer","Keller","Garage","Hauswirtschaftsraum","Dachboden","Garten","Terrasse"];
function roomField(){
  var cur=D.groom,own=roomOwn||(cur&&ROOMS.indexOf(cur)<0);
  return '<div><label>'+t("mroom")+'</label><select data-room="1" data-k="groom"><option value="">'+esc(t("raumKeiner"))+'</option>'+
    ROOMS.map(function(r){return '<option'+(cur===r?' selected':'')+'>'+esc(r)+'</option>';}).join("")+
    '<option value="__own"'+(own?' selected':'')+'>'+esc(t("raumEigen"))+'</option></select>'+
    (own?'<input maxlength="24" placeholder="'+esc(t("raumEigenPh"))+'" value="'+esc(cur)+'" data-k="groom" style="margin-top:8px">':'')+'</div>';
}
function drawKonfig(){
  $("kbody").innerHTML='<div class="fields"><div><label>'+t("name")+'</label><input maxlength="24" value="'+esc(D.name)+'" placeholder="IR Bridge" data-k="name"></div>'+roomField()+'</div><div class="hint">'+esc(t("ortHint"))+'</div>';
}
document.addEventListener("change",function(e){
  var el=e.target,k=el.dataset&&el.dataset.k,v=el.value;
  if(!k||!D)return;
  if(el.dataset.room){roomOwn=v==="__own";D.groom=roomOwn?"":v;drawKonfig();return;}
  D[k]=v;
});
function save(btn,body){
  $(btn).disabled=true;
  api("POST","/api/config",body).then(function(r){
    if(r.restart)restarting(t("neustart"));else{setBrand(D);toast(t("gespeichert"));}
  }).catch(bad).then(function(){$(btn).disabled=false;});
}
function drawNetz(){
  var n=D.net,pw=function(has){return esc(t(has?"gespeichertPw":"leerPw"));};
  var f=function(id,l,v,x){return '<div><label for="'+id+'">'+t(l)+'</label><input id="'+id+'" value="'+esc(v)+'" autocomplete="off" autocapitalize="off"'+(x||"")+'></div>';};
  var p=function(id,l,has){return '<div><label for="'+id+'">'+t(l)+'</label><input id="'+id+'" type="password" placeholder="'+pw(has)+'" autocomplete="new-password"></div>';};
  var s=function(l,c){return '<div class="section"><h2>'+t(l)+'</h2><div class="card"><div class="fields">'+c+'</div></div></div>';};
  $("nbody").innerHTML=s("wlan1",f("ssid1","ssid",n.ssid1)+p("pass1","passwort",n.hasPass1)+wlanSuche("ssid1","pass1"))+s("wlan2",f("ssid2","ssid",n.ssid2)+p("pass2","passwort",n.hasPass2)+wlanSuche("ssid2","pass2"))+
    s("mqtt",f("host","host",n.host)+f("port","port",n.port,' type="number" min="1" max="65535"')+f("user","benutzer",n.user)+p("mpass","mqttPass",n.hasMqttPass));
}
function saveNetz(){
  $("saveN").disabled=true;
  api("POST","/api/network",{ssid1:$("ssid1").value,pass1:$("pass1").value,ssid2:$("ssid2").value,pass2:$("pass2").value,
    host:$("host").value,port:+$("port").value||1883,user:$("user").value,mqttPass:$("mpass").value})
    .then(function(){restarting(t("neustart"));}).catch(function(){bad();$("saveN").disabled=false;});
}
function setPw(pw,msg){
  api("POST","/api/password",{pw:pw}).then(function(){$("newPw").value="";toast(t(msg));}).catch(bad);
}
document.addEventListener("click",function(e){
  var id=e.target.id;
  if(id==="saveK")save("saveK",{name:D.name,groom:D.groom});
  else if(id==="saveN")saveNetz();
  else if(id==="pwSet"){if($("newPw").value.length<8)toast(t("pwKurz"));else setPw($("newPw").value,"pwset");}
  else if(id==="pwClr")setPw("","pwclr");
  else if(id==="werk"){if(window.confirm(t("werkWarn")))api("POST","/api/factory?ok=ja").then(function(){restarting(t("neustart"));}).catch(bad);}
});
)HTML";

static const XhUiPart UI_PARTS[] = XH_UI_PARTS_INIT(XH_P_TITLE, XH_P_HEADEXTRA, XH_P_LOGO, XH_P_DEVJS);
static const size_t UI_PARTS_N = sizeof(UI_PARTS) / sizeof(UI_PARTS[0]);
