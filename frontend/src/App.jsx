import { useState } from "react";
import LoginPage from "./LoginPage.jsx";
import HomePage from "./HomePage.jsx";

// Cambia esta constante a la IP pública de tu EC2 cuando esté lista
export const BACKEND = "http://localhost:18080";

export default function App() {
  // session: null | { usuario, id_partition }
  const [session, setSession] = useState(null);
  // page: "home" | "visualizer"
  const [page, setPage] = useState("home");

  const handleLogin = (sessionData) => {
    setSession(sessionData);
    setPage("home");
  };

  const handleLogout = () => {
    setSession(null);
    setPage("home");
  };

  if (page === "login") {
    return <LoginPage onLogin={handleLogin} onCancel={() => setPage("home")} />;
  }

  return (
    <HomePage
      session={session}
      onGoLogin={() => setPage("login")}
      onLogout={handleLogout}
      onGoVisualizer={() => setPage("visualizer")}
    />
  );
}