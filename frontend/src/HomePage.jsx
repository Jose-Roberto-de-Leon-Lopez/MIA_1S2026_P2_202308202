import { useState, useRef, useCallback } from "react";
import { BACKEND } from "./App.jsx";

function classifyLine(line) {
  if (line.startsWith("#"))     return "comment";
  if (line.startsWith("> "))    return "command";
  if (/error/i.test(line))      return "error";
  if (line.trim() === "")       return "blank";
  return "success";
}

const LINE_STYLES = {
  comment: { color: "#6c7086", opacity: 0.55 },
  command:  { color: "#ffffff" },
  error:    { color: "#f38ba8" },
  success:  { color: "#a6e3a1" },
  blank:    { color: "transparent" },
};

export default function HomePage({ session, onGoLogin, onLogout, onGoVisualizer }) {
  const [input, setInput]     = useState("");
  const [lines, setLines]     = useState([]);
  const [loading, setLoading] = useState(false);
  const fileRef   = useRef(null);
  const outputRef = useRef(null);

  const pushLine = (type, text) => {
    setLines(prev => {
      const next = [...prev, { type, text }];
      setTimeout(() => {
        if (outputRef.current)
          outputRef.current.scrollTop = outputRef.current.scrollHeight;
      }, 0);
      return next;
    });
  };

  const run = useCallback(async () => {
    const rawLines = input.split("\n").map(l => l.trim()).filter(l => l.length > 0);
    if (rawLines.length === 0) return;
    setLoading(true);
    setLines([]);

    for (const line of rawLines) {
      if (line.startsWith("#")) { pushLine("comment", line); continue; }
      pushLine("command", "> " + line);
      try {
        const res = await fetch(`${BACKEND}/analizar`, {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ comando: line }),
        });
        const data = await res.json();
        const output = (data.output ?? "").trim();
        if (output) {
          pushLine(/error/i.test(output) ? "error" : "success", output);
        }
      } catch {
        pushLine("error", `Error: no se pudo conectar al backend (${BACKEND})`);
      }
      pushLine("blank", "");
    }
    setLoading(false);
  }, [input]);

  const loadFile = useCallback((e) => {
    const file = e.target.files[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = (ev) => setInput(ev.target.result);
    reader.readAsText(file);
    e.target.value = "";
  }, []);

  const handleLogout = async () => {
    try {
      await fetch(`${BACKEND}/logout`, { method: "POST" });
    } catch { /* ignorar si backend no responde */ }
    onLogout();
  };

  const clear = () => { setInput(""); setLines([]); };

  return (
    <div style={s.root}>
      <header style={s.header}>
        <span style={s.logo}>C++Disk 2.0</span>
        <span style={s.subtitle}>Simulador EXT2/EXT3 · MIA</span>
        {loading && <span style={s.badge}>Ejecutando…</span>}

        {/* Botones de sesión — siempre visibles a la derecha */}
        <div style={s.sessionArea}>
          {session ? (
            <>
              <span style={s.sessionInfo}>
                👤 {session.usuario} · <span style={s.partId}>{session.id_partition}</span>
              </span>
              <button style={s.btnVisualizer} onClick={onGoVisualizer}>
                🗂 Visualizador
              </button>
              <button style={s.btnLogout} onClick={handleLogout}>
                ⏻ Cerrar Sesión
              </button>
            </>
          ) : (
            <button style={s.btnLogin} onClick={onGoLogin}>
              🔑 Iniciar Sesión
            </button>
          )}
        </div>
      </header>

      <div style={s.toolbar}>
        <button style={s.btnRun} onClick={run} disabled={loading}>▶ Ejecutar</button>
        <label style={s.btnLoad}>
          📂 Cargar Script
          <input type="file" accept=".smia,.txt" ref={fileRef} onChange={loadFile} hidden />
        </label>
        <button style={s.btnClear} onClick={clear}>✕ Limpiar</button>
      </div>

      <div style={s.panels}>
        <div style={s.panel}>
          <div style={s.label}>ENTRADA</div>
          <textarea
            style={s.textarea}
            value={input}
            onChange={e => setInput(e.target.value)}
            placeholder={"# Escribe comandos o carga un .smia\nmkdisk -size=10 -unit=M -path=/home/disco1.mia"}
            spellCheck={false}
          />
        </div>

        <div style={s.panel}>
          <div style={s.label}>SALIDA</div>
          <div ref={outputRef} style={s.output}>
            {lines.length === 0
              ? <span style={{ color: "#45475a" }}>Los resultados aparecerán aquí…</span>
              : lines.map((ln, i) => (
                  <div key={i} style={{ ...s.outputLine, ...LINE_STYLES[ln.type] }}>
                    {ln.text || "\u00A0"}
                  </div>
                ))
            }
          </div>
        </div>
      </div>
    </div>
  );
}

const s = {
  root:        { display:"flex", flexDirection:"column", height:"100vh", fontFamily:"'Courier New',monospace", background:"#1e1e2e", color:"#cdd6f4" },
  header:      { display:"flex", alignItems:"center", gap:"14px", padding:"10px 20px", background:"#181825", borderBottom:"1px solid #313244", flexWrap:"wrap" },
  logo:        { fontSize:"1rem", fontWeight:"bold", color:"#89b4fa" },
  subtitle:    { fontSize:"0.8rem", color:"#6c7086" },
  badge:       { fontSize:"0.75rem", background:"#f9e2af", color:"#1e1e2e", padding:"2px 8px", borderRadius:"4px" },
  sessionArea: { marginLeft:"auto", display:"flex", alignItems:"center", gap:"8px", flexWrap:"wrap" },
  sessionInfo: { fontSize:"0.8rem", color:"#a6e3a1" },
  partId:      { color:"#89b4fa" },
  btnLogin:    { padding:"6px 14px", background:"#89b4fa", color:"#1e1e2e", border:"none", borderRadius:"6px", cursor:"pointer", fontWeight:"bold", fontFamily:"inherit", fontSize:"0.8rem" },
  btnLogout:   { padding:"6px 14px", background:"#f38ba8", color:"#1e1e2e", border:"none", borderRadius:"6px", cursor:"pointer", fontWeight:"bold", fontFamily:"inherit", fontSize:"0.8rem" },
  btnVisualizer:{ padding:"6px 14px", background:"#a6e3a1", color:"#1e1e2e", border:"none", borderRadius:"6px", cursor:"pointer", fontWeight:"bold", fontFamily:"inherit", fontSize:"0.8rem" },
  toolbar:     { display:"flex", gap:"8px", padding:"10px 14px", background:"#181825", borderBottom:"1px solid #313244" },
  btnRun:      { padding:"7px 16px", background:"#a6e3a1", color:"#1e1e2e", border:"none", borderRadius:"6px", cursor:"pointer", fontWeight:"bold", fontFamily:"inherit", fontSize:"0.83rem" },
  btnLoad:     { padding:"7px 16px", background:"#89b4fa", color:"#1e1e2e", borderRadius:"6px", cursor:"pointer", fontWeight:"bold", fontFamily:"inherit", fontSize:"0.83rem", userSelect:"none" },
  btnClear:    { padding:"7px 16px", background:"#45475a", color:"#cdd6f4", border:"none", borderRadius:"6px", cursor:"pointer", fontWeight:"bold", fontFamily:"inherit", fontSize:"0.83rem" },
  panels:      { display:"grid", gridTemplateColumns:"1fr 1fr", gap:"12px", flex:1, padding:"14px", overflow:"hidden" },
  panel:       { display:"flex", flexDirection:"column", gap:"6px", overflow:"hidden" },
  label:       { fontSize:"0.7rem", letterSpacing:"0.1em", color:"#6c7086", fontWeight:"bold" },
  textarea:    { flex:1, resize:"none", background:"#11111b", color:"#cdd6f4", border:"1px solid #313244", borderRadius:"8px", padding:"12px", fontFamily:"'Courier New',monospace", fontSize:"0.85rem", lineHeight:"1.6", outline:"none" },
  output:      { flex:1, background:"#11111b", border:"1px solid #313244", borderRadius:"8px", padding:"12px", overflowY:"auto", fontFamily:"'Courier New',monospace", fontSize:"0.85rem", lineHeight:"1.6" },
  outputLine:  { whiteSpace:"pre-wrap", wordBreak:"break-all" },
};