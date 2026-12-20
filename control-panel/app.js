(() => {
  const $ = (selector, root = document) => root.querySelector(selector);
  const $$ = (selector, root = document) => Array.from(root.querySelectorAll(selector));
  const titles = { overview:'Overview', hardware:'Hardware link', devices:'Devices', telemetry:'Telemetry', events:'Event log', firmware:'Firmware & OTA', recipes:'Recipes', settings:'Configuration' };
  const state = {
    view:'overview', drafts:[], toastTimer:null, modalType:null,
    serialPort:null, serialReader:null, serialWriter:null, serialBuffer:'',
    serialConnected:false, commandCount:0, selectedLed:0, serialReadTask:null,
  };

  function escapeHtml(value) {
    return String(value).replace(/[&<>"']/g, (char) => ({ '&':'&amp;', '<':'&lt;', '>':'&gt;', '"':'&quot;', "'":'&#39;' })[char]);
  }
  function toast(message) {
    const node = $('#toast');
    node.textContent = message;
    node.classList.add('show');
    clearTimeout(state.toastTimer);
    state.toastTimer = setTimeout(() => node.classList.remove('show'), 2600);
  }
  function navigate(view) {
    if (!titles[view]) return;
    state.view = view;
    $$('.view').forEach((node) => node.classList.toggle('active', node.id === 'view-' + view));
    $$('.nav-link').forEach((node) => node.classList.toggle('active', node.dataset.view === view));
    $('#breadcrumbTitle').textContent = titles[view];
    $('#sidebar').classList.remove('mobile-open');
    window.scrollTo({ top:0, behavior:'smooth' });
  }
  function setHardwareConnection(connected, message) {
    state.serialConnected = connected;
    const banner = $('#hwBanner');
    if (banner) {
      banner.classList.toggle('connected', connected);
      $('#hwConnectionTitle').textContent = connected ? 'USB board connected' : 'USB board not connected';
      $('#hwConnectionText').textContent = message || (connected ? 'USB serial channel is open. Waiting for firmware hello.' : 'Connect the Waveshare board over USB Serial/JTAG.');
    }
    const connect = $('#connectUsb');
    const disconnect = $('#disconnectUsb');
    if (connect) connect.disabled = connected;
    if (disconnect) disconnect.disabled = !connected;
    if (connected) {
      const status = $('#hwLastEvent');
      if (status) status.textContent = 'USB CONNECTED';
    }
  }

  function addHardwareLog(direction, message, tone = '') {
    const log = $('#hwCommandLog');
    if (!log) return;
    const empty = $('.log-empty', log);
    if (empty) empty.remove();
    const row = document.createElement('div');
    row.className = 'command-entry';
    const time = document.createElement('span');
    time.className = 'log-time';
    time.textContent = new Date().toLocaleTimeString();
    const text = document.createElement('span');
    text.className = direction === 'out' ? 'log-out' : tone === 'warn' ? 'log-warn' : 'log-in';
    text.textContent = direction === 'out' ? '→ ' + message : '← ' + message;
    row.append(time, text);
    log.appendChild(row);
    while (log.children.length > 35) log.firstElementChild.remove();
    log.scrollTop = log.scrollHeight;
    const last = $('#hwLastEvent');
    if (last) last.textContent = direction === 'out' ? 'COMMAND SENT' : 'FIRMWARE REPLY';
  }

  async function sendHardwareCommand(command) {
    if (!state.serialConnected || !state.serialWriter) {
      toast('Connect the Waveshare USB serial port first.');
      return false;
    }
    try {
      await state.serialWriter.write(new TextEncoder().encode(command + '\n'));
      state.commandCount += 1;
      const counter = $('#hwCommandCount');
      if (counter) counter.textContent = state.commandCount + ' COMMANDS';
      addHardwareLog('out', command);
      return true;
    } catch (error) {
      addHardwareLog('in', 'USB write failed: ' + error.message, 'warn');
      toast('USB write failed. Check the cable and port.');
      return false;
    }
  }

  function renderI2cAddresses(addresses) {
    const target = $('#hwI2cList');
    if (!target) return;
    target.replaceChildren();
    if (!Array.isArray(addresses) || addresses.length === 0) {
      const empty = document.createElement('span');
      empty.className = 'address-empty';
      empty.textContent = 'No I²C ACK addresses reported';
      target.appendChild(empty);
      return;
    }
    addresses.forEach((address) => {
      const chip = document.createElement('span');
      chip.className = 'address-chip';
      chip.textContent = String(address);
      target.appendChild(chip);
    });
  }

  function handleHardwareMessage(message) {
    if (!message || typeof message !== 'object') return;
    if (message.type === 'hello') {
      $('#hwBoard').textContent = message.board || 'ESP32-S3';
      $('#hwFirmware').textContent = message.firmware || 'Firmware connected';
      addHardwareLog('in', 'HELLO / ' + (message.protocol || 'USB') + ' / LEDs=' + (message.led_count ?? '?'));
      void sendHardwareCommand('STATUS');
      return;
    }
    if (message.type === 'status') {
      $('#hwBoard').textContent = message.chip || 'ESP32-S3';
      $('#hwFlash').textContent = message.flash_bytes ? (message.flash_bytes / 1048576).toFixed(0) + ' MB' : '—';
      $('#hwPsram').textContent = message.psram_bytes ? (message.psram_bytes / 1048576).toFixed(0) + ' MB' : '—';
      $('#hwHeap').textContent = message.heap_8bit_free ? Math.round(message.heap_8bit_free / 1024) + ' KB' : '—';
      $('#hwChip').textContent = message.chip ? message.chip + ' rev ' + (message.revision ?? '?') : '—';
      $('#hwCores').textContent = message.cores ?? '—';
      $('#hwInternalHeap').textContent = message.internal_heap_free ? Math.round(message.internal_heap_free / 1024) + ' KB' : '—';
      $('#hwI2cCount').textContent = message.i2c_count ?? '—';
      if (Array.isArray(message.i2c_addresses)) renderI2cAddresses(message.i2c_addresses);
      addHardwareLog('in', 'STATUS / flash=' + (message.flash_bytes || 0) + ' / psram=' + (message.psram_bytes || 0) + ' / I2C=' + (message.i2c_count ?? 0));
      return;
    }
    if (message.type === 'scan') {
      $('#hwI2cCount').textContent = message.i2c_count ?? (message.i2c_addresses || []).length;
      renderI2cAddresses(message.i2c_addresses);
      addHardwareLog('in', 'I2C SCAN / ' + (message.i2c_addresses || []).join(', '));
      return;
    }
    if (message.type === 'ack') {
      addHardwareLog('in', message.command + ' / ' + (message.message || (message.ok ? 'OK' : 'ERROR')), message.ok ? '' : 'warn');
      return;
    }
    if (message.type === 'servo_preview') {
      const result = $('#servoResult');
      result.className = 'servo-result ' + (message.received ? 'blocked' : '');
      result.innerHTML = '';
      const dot = document.createElement('span');
      dot.className = 'status-dot amber';
      const text = document.createElement('span');
      text.textContent = message.received
        ? 'Firmware received ' + message.angle_degrees + '° on channel ' + message.channel + ', but kept PWM output disabled. ' + message.reason
        : 'Invalid preview command rejected by firmware.';
      result.append(dot, text);
      addHardwareLog('in', 'SERVO PREVIEW / RX=' + message.received + ' / angle=' + message.angle_degrees + '°', 'warn');
    }
  }

  async function serialReadLoop(port) {
    const decoder = new TextDecoder();
    const reader = port.readable.getReader();
    state.serialReader = reader;
    try {
      while (true) {
        const { value, done } = await reader.read();
        if (done) break;
        state.serialBuffer += decoder.decode(value, { stream:true });
        let newline;
        while ((newline = state.serialBuffer.indexOf('\n')) >= 0) {
          const line = state.serialBuffer.slice(0, newline).replace(/\r/g, '').trim();
          state.serialBuffer = state.serialBuffer.slice(newline + 1);
          const marker = line.indexOf('@@');
          if (marker < 0) continue;
          const raw = line.slice(marker + 2).trim();
          try {
            handleHardwareMessage(JSON.parse(raw));
          } catch {
            addHardwareLog('in', 'Invalid firmware JSON frame', 'warn');
          }
        }
      }
    } catch (error) {
      if (state.serialConnected) addHardwareLog('in', 'USB read stopped: ' + error.message, 'warn');
    } finally {
      try { reader.releaseLock(); } catch {}
      state.serialReader = null;
      if (state.serialPort === port) {
        state.serialConnected = false;
        if (state.serialWriter) {
          try { state.serialWriter.releaseLock(); } catch {}
        }
        state.serialWriter = null;
        state.serialPort = null;
        setHardwareConnection(false, 'USB serial disconnected. Reconnect the board to continue.');
      }
    }
  }

  async function connectHardwareUsb() {
    if (!('serial' in navigator)) {
      toast('Web Serial needs desktop Chrome or Edge over HTTPS.');
      return;
    }
    try {
      const port = await navigator.serial.requestPort();
      await port.open({ baudRate:115200, bufferSize:4096 });
      state.serialPort = port;
      state.serialWriter = port.writable.getWriter();
      state.serialBuffer = '';
      state.commandCount = 0;
      setHardwareConnection(true, 'USB Serial/JTAG open at 115200 baud. Waiting for firmware response.');
      addHardwareLog('in', 'USB port opened by browser');
      state.serialReadTask = serialReadLoop(port);
      await sendHardwareCommand('PING');
      await sendHardwareCommand('STATUS');
      await sendHardwareCommand('SCAN');
    } catch (error) {
      setHardwareConnection(false, error.message || 'USB connection was not opened.');
      toast('Could not connect USB: ' + (error.message || 'unknown error'));
    }
  }

  async function disconnectHardwareUsb() {
    const port = state.serialPort;
    if (!port) return;
    try {
      if (state.serialReader) await state.serialReader.cancel();
      if (state.serialReadTask) await state.serialReadTask;
      if (state.serialWriter) {
        try { state.serialWriter.releaseLock(); } catch {}
      }
      await port.close();
    } catch (error) {
      addHardwareLog('in', 'USB close: ' + error.message, 'warn');
    } finally {
      state.serialPort = null;
      state.serialReader = null;
      state.serialWriter = null;
      setHardwareConnection(false, 'USB port closed by operator.');
    }
  }

  function updateLedSelection(index) {
    state.selectedLed = Math.max(0, Math.min(6, index));
    $('.led-pixel').forEach((node) => node.classList.toggle('selected', Number(node.dataset.ledIndex) === state.selectedLed));
    $('#selectedLedLabel').textContent = String(state.selectedLed + 1).padStart(2, '0');
  }

  async function applySelectedLed() {
    const hex = $('#ledColor').value.replace('#', '');
    const red = Math.round(parseInt(hex.slice(0,2), 16) * 48 / 255);
    const green = Math.round(parseInt(hex.slice(2,4), 16) * 48 / 255);
    const blue = Math.round(parseInt(hex.slice(4,6), 16) * 48 / 255);
    const ok = await sendHardwareCommand('LED ' + state.selectedLed + ' ' + red + ' ' + green + ' ' + blue);
    if (ok) {
      const pixel = $('.led-pixel[data-led-index="' + state.selectedLed + '"] i');
      if (pixel) pixel.style.background = '#' + hex;
      toast('LED ' + (state.selectedLed + 1) + ' color command sent.');
    }
  }

  async function runLedSelfTest() {
    const colors = [
      [48,0,0], [48,15,0], [40,32,0], [0,40,8],
      [0,30,40], [0,8,48], [32,0,40],
    ];
    for (let i = 0; i < colors.length; i += 1) {
      const [r,g,b] = colors[i];
      if (!(await sendHardwareCommand('LED ' + i + ' ' + r + ' ' + g + ' ' + b))) return;
      const pixel = $('.led-pixel[data-led-index="' + i + '"] i');
      if (pixel) pixel.style.background = 'rgb(' + r*5 + ',' + g*5 + ',' + b*5 + ')';
      await new Promise((resolve) => setTimeout(resolve, 180));
    }
    toast('Seven-colour LED test commands sent.');
  }

  async function handleHardwareAction(action) {
    if (action === 'refresh' || action === 'status') return void await sendHardwareCommand('STATUS');
    if (action === 'scan') return void await sendHardwareCommand('SCAN');
    if (action === 'ping') return void await sendHardwareCommand('PING');
    if (action === 'led-test') return void await runLedSelfTest();
    if (action === 'led-clear') {
      if (await sendHardwareCommand('CLEAR')) {
        $('.led-pixel i').forEach((pixel) => { pixel.style.background = '#31382c'; });
      }
      return;
    }
    if (action === 'led-all-green') {
      if (await sendHardwareCommand('LEDALL 0 32 0')) {
        $('.led-pixel i').forEach((pixel) => { pixel.style.background = '#00a050'; });
      }
      return;
    }
    if (action === 'apply-led') return void await applySelectedLed();
    if (action === 'servo-preview') {
      const angle = Number($('#servoAngle').value);
      await sendHardwareCommand('SERVO_PREVIEW 0 ' + angle);
    }
  }

  function openModal(type, recipeName) {
    state.modalType = type;
    const title = type === 'release' ? 'Create firmware draft' : type === 'recipe' ? 'Create recipe draft' : 'Device enrollment';
    $('#modalEyebrow').textContent = type === 'release' ? 'RELEASE LIBRARY / LOCAL ONLY' : 'CONFIGURATION / LOCAL ONLY';
    $('#modalTitle').textContent = title;
    const body = $('#modalBody');
    if (type === 'release') {
      body.innerHTML = '<label class="form-field">Release version<input id="draftVersion" placeholder="0.1.1-dev" value="0.1.1-dev" maxlength="32"></label>' +
        '<label class="form-field">Target board<select id="draftTarget"><option>ESP32-S3</option><option>ESP32 (legacy reference only)</option></select></label>' +
        '<label class="form-field">Release notes<textarea id="draftNotes" rows="3" placeholder="Describe changes and known limitations"></textarea></label>' +
        '<label class="form-field file-field">Firmware binary (optional)<input id="draftBinary" type="file" accept=".bin,.elf,.map"><small id="fileHint">File is inspected locally only; not uploaded or signed.</small></label>' +
        '<div class="form-warning">A draft is not a signed OTA release. Production promotion requires reproducible builds, secure signing, compatibility checks and a rollback-tested device.</div>';
    } else if (type === 'recipe') {
      body.innerHTML = '<label class="form-field">Recipe name<input id="draftRecipeName" value="' + escapeHtml(recipeName || 'New coffee recipe') + '" maxlength="48"></label>' +
        '<label class="form-field">Water volume (ml)<input id="draftWater" type="number" min="20" max="400" value="180"></label>' +
        '<label class="form-field">Instant coffee (g)<input id="draftCoffee" type="number" min="0.2" max="20" step="0.1" value="2"></label>' +
        '<div class="form-warning">Draft values are illustrative. They are not sent to the machine and must be reviewed against dispenser calibration and temperature safety limits.</div>';
    } else {
      body.innerHTML = '<label class="form-field">Device label<input id="draftDevice" value="FGM-COFFEE-001" maxlength="48"></label>' +
        '<label class="form-field">Hardware profile<select id="draftHardware"><option>ESP32-S3 / 8 MB (provisional)</option></select></label>' +
        '<div class="form-warning">Enrollment is not active. A production claim token and unique device credentials must be generated by the backend after hardware commissioning.</div>';
    }
    $('#modal').hidden = false;
    document.body.classList.add('modal-open');
    const first = $('input,select,textarea', body);
    if (first) first.focus();
    $('#modalSave').textContent = type === 'device' ? 'Save local record' : 'Save local draft';
  }
  function closeModal() {
    $('#modal').hidden = true;
    document.body.classList.remove('modal-open');
    state.modalType = null;
  }
  function saveDraft() {
    const type = state.modalType;
    if (!type) return;
    let item;
    if (type === 'release') {
      const version = $('#draftVersion').value.trim();
      if (!version) return toast('Enter a release version first.');
      const file = $('#draftBinary').files[0];
      item = { type, name:version, target:$('#draftTarget').value, notes:$('#draftNotes').value.trim(), file:file ? file.name : 'No binary attached', savedAt:new Date().toISOString() };
    } else if (type === 'recipe') {
      const name = $('#draftRecipeName').value.trim();
      const water = Number($('#draftWater').value);
      const coffee = Number($('#draftCoffee').value);
      if (!name || water < 20 || water > 400 || coffee < 0.2 || coffee > 20) return toast('Check the recipe fields and ranges.');
      item = { type, name, water, coffee, savedAt:new Date().toISOString() };
    } else {
      const name = $('#draftDevice').value.trim();
      if (!name) return toast('Enter a device label.');
      item = { type, name, target:$('#draftHardware').value, savedAt:new Date().toISOString() };
    }
    state.drafts.unshift(item);
    try { localStorage.setItem('fingeen-control-drafts', JSON.stringify(state.drafts)); } catch {}
    closeModal();
    toast('Local draft saved. No machine action was sent.');
    if (type === 'release') navigate('firmware');
    if (type === 'recipe') navigate('recipes');
    if (type === 'device') navigate('devices');
    renderDrafts();
  }
  function renderDrafts() {
    const releaseEmpty = $('.release-empty');
    const releaseDrafts = state.drafts.filter((item) => item.type === 'release');
    if (releaseEmpty && releaseDrafts.length) {
      releaseEmpty.innerHTML = '<div class="draft-list-title">LOCAL RELEASE DRAFTS</div>' + releaseDrafts.map((item) =>
        '<div class="draft-row"><span class="draft-symbol">⇧</span><span><b>' + escapeHtml(item.name) + '</b><small>' + escapeHtml(item.target) + ' · ' + escapeHtml(item.file) + '</small></span><em>DRAFT / NOT SIGNED</em></div>'
      ).join('');
    }
    const recipeCards = $('.recipe-grid');
    const recipeDrafts = state.drafts.filter((item) => item.type === 'recipe');
    if (recipeCards && recipeDrafts.length) {
      recipeDrafts.forEach((item) => {
        if ($$('.recipe-card[data-draft]').some((node) => node.dataset.draft === item.name)) return;
        const card = document.createElement('article');
        card.className = 'panel recipe-card';
        card.dataset.draft = item.name;
        card.innerHTML = '<div class="recipe-symbol">☕</div><div class="recipe-meta"><span class="subtle-tag">LOCAL DRAFT</span><span class="recipe-type">CUSTOM</span></div><h3>' + escapeHtml(item.name) + '</h3><p>Local recipe profile · review required</p><div class="recipe-stats"><span>Water<b>' + item.water + ' ml</b></span><span>Coffee<b>' + item.coffee + ' g</b></span><span>Sync<b>Disabled</b></span></div><span class="component-state pending">NOT SYNCED</span>';
        recipeCards.insertBefore(card, $('.add-recipe', recipeCards));
      });
    }
  }
  function exportLogs() {
    const lines = [
      'timestamp,level,event,detail',
      'project-setup,INFO,control-panel-initialized,no-device-interaction',
      'open,WARNING,hardware-commissioning-required,gpio-and-safety-review-open',
      'source-review,INFO,esp32s3-scaffold-detected,actuator-outputs-disabled',
      'pending,INFO,device-enrollment-not-started,waiting-for-provisioning',
      'pending,WARNING,ota-signing-key-not-configured,no-firmware-promotion',
    ];
    const blob = new Blob([lines.join('\n')], { type:'text/csv' });
    const href = URL.createObjectURL(blob);
    const link = document.createElement('a');
    link.href = href;
    link.download = 'fingeen-control-project-events.csv';
    link.click();
    URL.revokeObjectURL(href);
    toast('Project event notes exported.');
  }

  document.addEventListener('click', (event) => {
    const nav = event.target.closest('[data-view]');
    if (nav) return navigate(nav.dataset.view);
    const viewLink = event.target.closest('[data-view-link]');
    if (viewLink) return navigate(viewLink.dataset.viewLink);
    const actionNode = event.target.closest('[data-action]');
    if (!actionNode) return;
    const action = actionNode.dataset.action;
    if (action === 'new-release') openModal('release');
    else if (action === 'new-recipe') openModal('recipe', '');
    else if (action === 'enroll') openModal('device');
    else if (action === 'edit-recipe') openModal('recipe', actionNode.dataset.recipe);
    else if (action === 'close-modal') closeModal();
    else if (action === 'refresh') toast('No device connection. Waiting for the first heartbeat.');
    else if (action === 'notifications') toast('No device-generated notifications yet.');
    else if (action === 'export-logs') exportLogs();
    else if (action === 'device-detail') toast('Device profile is not enrolled yet.');
  });
  $('#mobileMenu').addEventListener('click', () => $('#sidebar').classList.toggle('mobile-open'));
  $('#connectUsb').addEventListener('click', connectHardwareUsb);
  $('#disconnectUsb').addEventListener('click', disconnectHardwareUsb);
  $('#servoAngle').addEventListener('input', (event) => {
    $('#servoAngleLabel').textContent = event.target.value + '°';
    $('#servoAngleVisual').textContent = event.target.value + '°';
  });
  $('.led-pixel').forEach((button) => button.addEventListener('click', () => updateLedSelection(Number(button.dataset.ledIndex))));
  $('.led-presets button').forEach((button) => button.addEventListener('click', async () => {
    const palette = { red:'#ff3333', green:'#20d987', blue:'#378cff', amber:'#ffb52e', purple:'#ba72ff' };
    $('#ledColor').value = palette[button.dataset.ledPreset] || '#18d58a';
    await applySelectedLed();
  }));
  $('[data-hw-action]').forEach((button) => button.addEventListener('click', () => void handleHardwareAction(button.dataset.hwAction)));
  if (!('serial' in navigator)) {
    $('#connectUsb').disabled = true;
    setHardwareConnection(false, 'Web Serial is unavailable. Open this page in desktop Chrome/Edge over HTTPS.');
  } else {
    setHardwareConnection(false, 'Open in desktop Chrome/Edge, then connect the board USB Serial/JTAG port.');
  }
  $('#modalSave').addEventListener('click', saveDraft);
  $('#modal').addEventListener('click', (event) => { if (event.target === $('#modal')) closeModal(); });
  document.addEventListener('keydown', (event) => { if (event.key === 'Escape' && !$('#modal').hidden) closeModal(); });
  try { state.drafts = JSON.parse(localStorage.getItem('fingeen-control-drafts') || '[]'); } catch { state.drafts = []; }
  renderDrafts();
})();