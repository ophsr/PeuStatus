#pragma once

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#090d18">
  <title>Peu Status</title>

  <style>
    :root {
      color-scheme: dark;
      --bg: #090d18;
      --surface: rgba(20, 27, 46, .78);
      --surface-strong: #151c2f;
      --border: rgba(255, 255, 255, .09);
      --text: #f7f8fc;
      --muted: #9ba7bf;
      --accent: #7c5cff;
      --accent-light: #a995ff;
      --shadow: 0 24px 70px rgba(0, 0, 0, .35);
    }

    * {
      box-sizing: border-box;
    }

    body {
      min-height: 100vh;
      margin: 0;
      padding: 24px;
      display: grid;
      place-items: center;
      overflow-x: hidden;
      color: var(--text);
      font-family: Inter, ui-sans-serif, system-ui, -apple-system,
                   BlinkMacSystemFont, "Segoe UI", sans-serif;
      background:
        radial-gradient(circle at 10% 10%, rgba(124, 92, 255, .22), transparent 32%),
        radial-gradient(circle at 90% 85%, rgba(20, 184, 166, .15), transparent 30%),
        var(--bg);
    }

    body::before {
      content: "";
      position: fixed;
      inset: 0;
      pointer-events: none;
      opacity: .32;
      background-image:
        linear-gradient(rgba(255,255,255,.025) 1px, transparent 1px),
        linear-gradient(90deg, rgba(255,255,255,.025) 1px, transparent 1px);
      background-size: 32px 32px;
      mask-image: linear-gradient(to bottom, black, transparent);
    }

    .app {
      width: min(100%, 760px);
      position: relative;
    }

    .topbar {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 16px;
      margin-bottom: 20px;
    }

    .brand {
      display: flex;
      align-items: center;
      gap: 12px;
      font-size: 20px;
      font-weight: 800;
      letter-spacing: -.03em;
    }

    .brand-mark {
      width: 42px;
      height: 42px;
      display: grid;
      place-items: center;
      border: 1px solid rgba(255,255,255,.15);
      border-radius: 14px;
      background: linear-gradient(145deg, var(--accent-light), var(--accent));
      box-shadow: 0 12px 28px rgba(124, 92, 255, .35);
    }

    .online {
      display: flex;
      align-items: center;
      gap: 8px;
      padding: 8px 12px;
      color: #b9f8d1;
      font-size: 12px;
      font-weight: 700;
      border: 1px solid rgba(74, 222, 128, .2);
      border-radius: 999px;
      background: rgba(34, 197, 94, .09);
    }

    .online::before {
      content: "";
      width: 7px;
      height: 7px;
      border-radius: 50%;
      background: #4ade80;
      box-shadow: 0 0 12px #4ade80;
    }

    .panel {
      padding: clamp(24px, 5vw, 48px);
      border: 1px solid var(--border);
      border-radius: 30px;
      background: var(--surface);
      box-shadow: var(--shadow);
      backdrop-filter: blur(18px);
    }

    .eyebrow {
      margin: 0 0 10px;
      color: var(--accent-light);
      font-size: 12px;
      font-weight: 800;
      letter-spacing: .14em;
      text-transform: uppercase;
    }

    h1 {
      margin: 0;
      font-size: clamp(32px, 7vw, 52px);
      line-height: 1.05;
      letter-spacing: -.055em;
    }

    .subtitle {
      max-width: 520px;
      margin: 14px 0 30px;
      color: var(--muted);
      font-size: 16px;
      line-height: 1.6;
    }

    .status-grid {
      display: grid;
      grid-template-columns: repeat(2, 1fr);
      gap: 14px;
    }

    .status-card {
      --status: #fff;
      width: 100%;
      min-height: 128px;
      padding: 20px;
      display: flex;
      align-items: center;
      gap: 16px;
      position: relative;
      overflow: hidden;
      color: var(--text);
      text-align: left;
      font: inherit;
      border: 1px solid var(--border);
      border-radius: 20px;
      background: rgba(255,255,255,.035);
      cursor: pointer;
      transition: transform .2s ease, border-color .2s ease,
                  background .2s ease, box-shadow .2s ease;
      -webkit-tap-highlight-color: transparent;
    }

    .status-card::after {
      content: "";
      width: 110px;
      height: 110px;
      position: absolute;
      right: -45px;
      bottom: -60px;
      border-radius: 50%;
      background: var(--status);
      opacity: .13;
      filter: blur(2px);
      transition: transform .2s ease;
    }

    .status-card:hover {
      transform: translateY(-3px);
      border-color: color-mix(in srgb, var(--status) 45%, transparent);
      background: color-mix(in srgb, var(--status) 8%, transparent);
      box-shadow: 0 14px 32px rgba(0,0,0,.2);
    }

    .status-card:hover::after {
      transform: scale(1.15);
    }

    .status-card:active {
      transform: scale(.98);
    }

    .status-card.selected {
      border-color: var(--status);
      background: color-mix(in srgb, var(--status) 13%, transparent);
      box-shadow: 0 0 0 3px color-mix(in srgb, var(--status) 14%, transparent);
    }

    .status-card:disabled {
      cursor: wait;
      opacity: .65;
    }

    .livre { --status: #2dd881; }
    .reuniao { --status: #ff5964; }
    .ausente { --status: #ffbf3f; }
    .nao-perturbe { --status: #4d8dff; }

    .icon {
      width: 50px;
      height: 50px;
      flex: 0 0 50px;
      display: grid;
      place-items: center;
      color: var(--status);
      border: 1px solid color-mix(in srgb, var(--status) 25%, transparent);
      border-radius: 16px;
      background: color-mix(in srgb, var(--status) 10%, transparent);
    }

    .icon svg {
      width: 25px;
      height: 25px;
      fill: none;
      stroke: currentColor;
      stroke-width: 2;
      stroke-linecap: round;
      stroke-linejoin: round;
    }

    .status-copy {
      min-width: 0;
      display: grid;
      gap: 5px;
    }

    .status-copy strong {
      font-size: 17px;
    }

    .status-copy span {
      color: var(--muted);
      font-size: 13px;
    }

    .footer {
      margin-top: 22px;
      color: #66718a;
      font-size: 12px;
      text-align: center;
    }

    .toast {
      max-width: calc(100vw - 32px);
      padding: 12px 16px;
      display: flex;
      align-items: center;
      gap: 10px;
      position: fixed;
      left: 50%;
      bottom: 24px;
      z-index: 10;
      color: #fff;
      font-size: 14px;
      font-weight: 700;
      border: 1px solid rgba(255,255,255,.12);
      border-radius: 14px;
      background: #1d263d;
      box-shadow: 0 14px 40px rgba(0,0,0,.35);
      opacity: 0;
      transform: translate(-50%, 20px);
      pointer-events: none;
      transition: opacity .25s ease, transform .25s ease;
    }

    .toast.show {
      opacity: 1;
      transform: translate(-50%, 0);
    }

    .toast.error {
      background: #50232b;
    }

    @media (max-width: 600px) {
      body { padding: 18px; }
      .panel { border-radius: 24px; }
      .status-grid { grid-template-columns: 1fr; }
      .status-card { min-height: 100px; }
      .online span { display: none; }
    }

    @media (prefers-reduced-motion: reduce) {
      *, *::before, *::after {
        scroll-behavior: auto !important;
        transition: none !important;
      }
    }
  </style>
</head>

<body>
  <main class="app">
    <header class="topbar">
      <div class="brand">
        <div class="brand-mark" aria-hidden="true">
          <svg width="23" height="23" viewBox="0 0 24 24" fill="none"
               stroke="currentColor" stroke-width="2.2" stroke-linecap="round">
            <path d="M5 12h14M12 5v14"/>
          </svg>
        </div>
        Peu Status
      </div>
      <div class="online"><span>ESP32 conectado</span></div>
    </header>

    <section class="panel">
      <p class="eyebrow">Painel da sala</p>
      <h1>Como está o momento?</h1>
      <p class="subtitle">
        Escolha uma opção para atualizar instantaneamente o status exibido na tela.
      </p>

      <div class="status-grid">
        <button class="status-card livre" data-status="livre" data-label="Livre">
          <span class="icon" aria-hidden="true">
            <svg viewBox="0 0 24 24">
              <path d="m5 12 4 4L19 6"/>
            </svg>
          </span>
          <span class="status-copy">
            <strong>Livre</strong>
            <span>Pode entrar</span>
          </span>
        </button>

        <button class="status-card reuniao" data-status="reuniao" data-label="Em reunião">
          <span class="icon" aria-hidden="true">
            <svg viewBox="0 0 24 24">
              <rect x="3" y="5" width="18" height="16" rx="2"/>
              <path d="M16 3v4M8 3v4M3 11h18"/>
            </svg>
          </span>
          <span class="status-copy">
            <strong>Em reunião</strong>
            <span>Ocupado agora</span>
          </span>
        </button>

        <button class="status-card ausente" data-status="ausente" data-label="Ausente">
          <span class="icon" aria-hidden="true">
            <svg viewBox="0 0 24 24">
              <circle cx="12" cy="12" r="9"/>
              <path d="M12 7v5l3 2"/>
            </svg>
          </span>
          <span class="status-copy">
            <strong>Ausente</strong>
            <span>Volto em breve</span>
          </span>
        </button>

        <button class="status-card nao-perturbe" data-status="nao_perturbe"
                data-label="Não perturbe">
          <span class="icon" aria-hidden="true">
            <svg viewBox="0 0 24 24">
              <circle cx="12" cy="12" r="9"/>
              <path d="m6 6 12 12"/>
            </svg>
          </span>
          <span class="status-copy">
            <strong>Não perturbe</strong>
            <span>Preciso de foco</span>
          </span>
        </button>
      </div>
    </section>

    <p class="footer">Peu Status · controle local via ESP32</p>
  </main>

  <div class="toast" id="toast" role="status" aria-live="polite"></div>

  <script>
    const cards = document.querySelectorAll('.status-card');
    const toast = document.getElementById('toast');
    let toastTimer;

    function showToast(message, error = false) {
      toast.textContent = message;
      toast.classList.toggle('error', error);
      toast.classList.add('show');
      clearTimeout(toastTimer);
      toastTimer = setTimeout(() => toast.classList.remove('show'), 2500);
    }

    async function setStatus(card) {
      cards.forEach(button => button.disabled = true);

      try {
        const response = await fetch('/api/status', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ status: card.dataset.status })
        });

        if (!response.ok) throw new Error('Falha ao atualizar');

        cards.forEach(button => button.classList.remove('selected'));
        card.classList.add('selected');
        showToast('Status alterado para ' + card.dataset.label);
      } catch (error) {
        showToast('Não foi possível falar com o ESP32', true);
      } finally {
        cards.forEach(button => button.disabled = false);
      }
    }

    cards.forEach(card => {
      card.addEventListener('click', () => setStatus(card));
    });
  </script>
</body>
</html>
)rawliteral";
