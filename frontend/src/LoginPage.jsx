import { useState } from "react";
import { BACKEND } from "./App.jsx";

export default function LoginPage({ onLogin, onCancel }) {
  const [usuario, setUsuario] = useState("");
  const [password, setPassword] = useState("");
  const [idPartition, setIdPartition] = useState("");
  const [error, setError] = useState("");
  const [loading, setLoading] = useState(false);

  const handleSubmit = async () => {
    if (!usuario || !password || !idPartition) {
      setError("Todos los campos son obligatorios.");
      return;
    }
    setError("");
    setLoading(true);
    try {
      const res = await fetch(`${BACKEND}/login`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ usuario, password, id: idPartition }),
      });
      const data = await res.json();
      if (data.success) {
        onLogin({ usuario, id_partition: idPartition });
      } else {
        setError(data.message || "Credenciales incorrectas.");
      }
    } catch {
      // Si el backend aún no tiene /login, simula login exitoso para probar UI
      // QUITAR esta línea cuando el backend esté listo:
      // onLogin({ usuario, id_partition: idPartition });
      setError(`No se pudo conectar al backend (${BACKEND}).`);
    }
    setLoading(false);
  };

  return (
    <div style={s.root}>
      <div style={s.card}>
        <div style={s.title}>C++Disk 2.0</div>
        <div style={s.subtitle}>Iniciar Sesión</div>

        <label style={s.label}>ID de Partición</label>
        <input
          style={s.input}
          value={idPartition}
          onChange={e => setIdPartition(e.target.value)}
          placeholder="ej. 341A"
          spellCheck={false}
        />

        <label style={s.label}>Usuario</label>
        <input
          style={s.input}
          value={usuario}
          onChange={e => setUsuario(e.target.value)}
          placeholder="root"
          spellCheck={false}
          autoComplete="off"
        />

        <label style={s.label}>Contraseña</label>
        <input
          style={s.input}
          type="password"
          value={password}
          onChange={e => setPassword(e.target.value)}
          placeholder="••••••••"
        />

        {error && <div style={s.error}>{error}</div>}

        <div style={s.actions}>
          <button style={s.btnCancel} onClick={onCancel} disabled={loading}>
            Cancelar
          </button>
          <button style={s.btnLogin} onClick={handleSubmit} disabled={loading}>
            {loading ? "Entrando…" : "Entrar"}
          </button>
        </div>
      </div>
    </div>
  );
}

const s = {
  root: {
    display: "flex", alignItems: "center", justifyContent: "center",
    height: "100vh", background: "#1e1e2e", fontFamily: "'Courier New', monospace",
  },
  card: {
    background: "#181825", border: "1px solid #313244", borderRadius: "12px",
    padding: "36px 40px", width: "360px", display: "flex", flexDirection: "column", gap: "10px",
  },
  title: { fontSize: "1.2rem", fontWeight: "bold", color: "#89b4fa", marginBottom: "2px" },
  subtitle: { fontSize: "0.85rem", color: "#6c7086", marginBottom: "12px" },
  label: { fontSize: "0.72rem", color: "#a6adc8", letterSpacing: "0.08em", fontWeight: "bold" },
  input: {
    background: "#11111b", border: "1px solid #313244", borderRadius: "6px",
    padding: "9px 12px", color: "#cdd6f4", fontFamily: "'Courier New', monospace",
    fontSize: "0.88rem", outline: "none", marginBottom: "4px",
  },
  error: { color: "#f38ba8", fontSize: "0.8rem", marginTop: "4px" },
  actions: { display: "flex", gap: "10px", marginTop: "14px" },
  btnCancel: {
    flex: 1, padding: "9px", background: "#45475a", color: "#cdd6f4", border: "none",
    borderRadius: "6px", cursor: "pointer", fontFamily: "'Courier New', monospace", fontSize: "0.85rem",
  },
  btnLogin: {
    flex: 1, padding: "9px", background: "#89b4fa", color: "#1e1e2e", border: "none",
    borderRadius: "6px", cursor: "pointer", fontWeight: "bold",
    fontFamily: "'Courier New', monospace", fontSize: "0.85rem",
  },
};