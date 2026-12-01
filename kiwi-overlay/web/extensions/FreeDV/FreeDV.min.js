function freedv_text(id, value) {
   var element = w3_el(id);
   if (element) element.textContent = String(value);
}

var freedv = {
   ext_name: 'FreeDV',
   first_time: true,
   running: false,
   testing: false,
   test_available: false,
   test_700d_available: false,
   test_rade_available: false,
   test_radev2_available: false,
   test_mode: '700D',
   test_synced: false,
   test_audio: false,
   test_armed: false,
   test_arm_timer: null,
   test_progress_timer: null,
   last_test_result: '',
   reporter_enabled: false,
   reporter_opt_in: false,
   reporter_callsign: '',
   reporter_grid: '',
   reporter_message: '',
   rade_enabled: false,
   radev2_enabled: false,
   mode: 'RADEV1',
   calling_index: 0,
   manual_frequency: '',
   reporter_frequencies: [],
   reporter_frequency_value: null,
   reporter_frequency_timer: null,
   calling_frequencies: [
      { label: 'Select a station or frequency', kHz: 0, sideband: '' },
      { label: '160 m - 1.870 MHz LSB', kHz: 1870, sideband: 'lsb' },
      { label: '80 m - 3.625 MHz LSB', kHz: 3625, sideband: 'lsb' },
      { label: '80 m - 3.643 MHz LSB', kHz: 3643, sideband: 'lsb' },
      { label: '80 m - 3.693 MHz LSB', kHz: 3693, sideband: 'lsb' },
      { label: '80 m - 3.697 MHz LSB', kHz: 3697, sideband: 'lsb' },
      { label: '80 m - 3.803 MHz LSB', kHz: 3803, sideband: 'lsb' },
      { label: '60 m - 5.4035 MHz USB', kHz: 5403.5, sideband: 'usb' },
      { label: '60 m - 5.3685 MHz USB', kHz: 5368.5, sideband: 'usb' },
      { label: '40 m - 7.177 MHz LSB', kHz: 7177, sideband: 'lsb' },
      { label: '40 m - 7.197 MHz LSB', kHz: 7197, sideband: 'lsb' },
      { label: '20 m - 14.236 MHz USB (most common)', kHz: 14236, sideband: 'usb' },
      { label: '20 m - 14.240 MHz USB', kHz: 14240, sideband: 'usb' },
      { label: '17 m - 18.118 MHz USB', kHz: 18118, sideband: 'usb' },
      { label: '15 m - 21.313 MHz USB', kHz: 21313, sideband: 'usb' },
      { label: '12 m - 24.933 MHz USB', kHz: 24933, sideband: 'usb' },
      { label: '10 m - 28.330 MHz USB', kHz: 28330, sideband: 'usb' },
      { label: '10 m - 28.720 MHz USB', kHz: 28720, sideband: 'usb' },
      { label: '10 GHz QO-100 - 10489.640 MHz USB', kHz: 10489640, sideband: 'usb' }
   ],
   legacy_modes: ['1600', '700C', '700D', '700E', '2400A', '2400B', '800XA'],
   modes: ['1600', '700C', '700D', '700E', '2400A', '2400B', '800XA'],
   filter_index: 0,
   filter_modes: ['Flat (recommended)', 'Mode +350 Hz', 'Mode +200 Hz', 'Mode +50 Hz'],
   filter_keys: ['flat', 'wide', 'normal', 'tight'],
   saved_setup: null,
   saved_passband: null,
   receiver_profile: null,
   saved_noise_filter: null,
   noise_filter_forced: false,
   saved_audio_comp: false,
   audio_comp_forced: false,
   generation: 0
};

// FreeDV HF waveforms are centred at 1500 Hz. These are the documented
// occupied RF bandwidths. FreeDV's own receiving guidance recommends a flat
// audio path without a narrow receiver DSP filter because the modem already
// contains its own matched filters. Mode-shaped profiles remain available as
// manual diagnostic overrides. John uses the same
// amateur voice convention: below 10 MHz is LSB except for the 60 metre
// allocation, which uses USB. Frequencies at 10 MHz and above use USB.
function freedv_sideband_for_frequency(freq_kHz)
{
   freq_kHz = +freq_kHz;
   if (freq_kHz >= 5250 && freq_kHz < 5450) return 'usb';
   return (freq_kHz < 10000)? 'lsb':'usb';
}

function freedv_band_for_frequency(freq_kHz)
{
   if (freq_kHz >= 1800 && freq_kHz <= 2000) return '160 m';
   if (freq_kHz >= 3500 && freq_kHz <= 4000) return '80 m';
   if (freq_kHz >= 5250 && freq_kHz <= 5450) return '60 m';
   if (freq_kHz >= 7000 && freq_kHz <= 7300) return '40 m';
   if (freq_kHz >= 10100 && freq_kHz <= 10150) return '30 m';
   if (freq_kHz >= 14000 && freq_kHz <= 14350) return '20 m';
   if (freq_kHz >= 18068 && freq_kHz <= 18168) return '17 m';
   if (freq_kHz >= 21000 && freq_kHz <= 21450) return '15 m';
   if (freq_kHz >= 24890 && freq_kHz <= 24990) return '12 m';
   if (freq_kHz >= 28000 && freq_kHz <= 29700) return '10 m';
   return '';
}

function freedv_calling_entries()
{
   return [freedv.calling_frequencies[0]].concat(freedv.reporter_frequencies,
      freedv.calling_frequencies.slice(1));
}

function freedv_calling_select_html()
{
   var labels = freedv_calling_entries().map(function(entry) { return entry.label; });
   return w3_select('id-freedv-calling w3-text-red', 'Stations / calling frequencies', '',
      'freedv.calling_index', freedv.calling_index, labels,
      'freedv_calling_frequency_cb');
}

function freedv_reporter_frequency_note()
{
   var tx_count = freedv.reporter_frequencies.filter(function(e) { return e.transmitting; }).length;
   var text = freedv.reporter_frequencies.length?
      tx_count +' transmitting &middot; '+ (freedv.reporter_frequencies.length - tx_count) +' advertised frequencies':
      'No live Reporter frequencies; static list remains available.';
   return text +' &middot; '+ w3_link('id-freedv-reporter-link w3-small',
      'https://qso.freedv.org/', 'Open Reporter');
}

// The decoder dashboard is deliberately a management-LAN service. Only offer
// the link when this receiver page was itself opened using a loopback, RFC1918
// or mDNS-local hostname. In particular, don't advertise an unreachable LAN
// URL to listeners using proxy.kiwisdr.com.
function freedv_is_local_page()
{
   var host = String(window.location.hostname || '').toLowerCase();
   if (host == 'localhost' || host == '::1' || host == '[::1]' ||
       host.endsWith('.local')) return true;
   if (/^(127|10)\./.test(host) || /^192\.168\./.test(host)) return true;
   var private_172 = host.match(/^172\.(\d+)\./);
   return !!(private_172 && +private_172[1] >= 16 && +private_172[1] <= 31);
}

function freedv_proxy_frame(value)
{
   if (!value || value.version !== 1 || !Number.isInteger(value.sequence) ||
       value.sequence < 1 || !Number.isInteger(value.sample_rate) ||
       value.sample_rate < 8000 || value.sample_rate > 192000 ||
       typeof value.bins != 'string' || !/^[0-9a-f]{512}$/.test(value.bins)) return null;
   var bins = [];
   for (var i = 0; i < 512; i += 2) {
      var v = parseInt(value.bins.slice(i, i+2), 16);
      if (v > 120) return null;
      bins.push(v);
   }
   return bins;
}

function freedv_proxy_diagnostics(status)
{
   var section = w3_el('id-freedv-proxy-diagnostics');
   if (!section || !section.open || document.hidden) return;
   var frame = status.diagnostics, bins = freedv_proxy_frame(frame);
   if (!bins) return;
   if (freedv.proxy_generation !== status.generation) {
      freedv.proxy_generation = status.generation;
      freedv.proxy_sequence = 0;
      var reset = w3_el('id-freedv-proxy-canvas');
      if (reset) reset.getContext('2d').clearRect(0, 0, 512, 200);
   }
   if (frame.sequence <= (freedv.proxy_sequence || 0)) return;
   freedv.proxy_sequence = frame.sequence;
   var canvas = w3_el('id-freedv-proxy-canvas');
   if (!canvas) return;
   var ctx = canvas.getContext('2d');
   // Fixed-size canvas and latest-only frames: no accumulating render queue.
   ctx.drawImage(canvas, 0, 80, 512, 119, 0, 81, 512, 119);
   ctx.fillStyle = '#20262d'; ctx.fillRect(0, 0, 512, 80);
   var sorted = bins.slice().sort(function(a,b) { return a-b; });
   var floor = sorted[51], ceiling = Math.max(floor+30, sorted[253]);
   ctx.strokeStyle = '#9cb5c8'; ctx.beginPath();
   bins.forEach(function(v, i) {
      var level = Math.max(0, Math.min(1, (v-floor)/(ceiling-floor)));
      if (i === 0) ctx.moveTo(0, 75-level*65); else ctx.lineTo(i*2, 75-level*65);
      ctx.fillStyle = 'rgb('+ Math.round(35+level*200) +','+
         Math.round(45+level*175) +','+ Math.round(65+level*70) +')';
      ctx.fillRect(i*2, 80, 2, 1);
   });
   ctx.stroke();
   ctx.fillStyle = '#e0e5ea'; ctx.font = '11px system-ui';
   ctx.fillText('0 Hz', 4, 13);
   ctx.fillText((frame.sample_rate/2000).toFixed(1)+' kHz', 460, 13);
   var snr = Number.isFinite(status.snr)? status.snr.toFixed(1)+' dB':'--';
   var offset = Number.isFinite(status.frequency_offset)? status.frequency_offset.toFixed(1)+' Hz':'--';
   w3_el('id-freedv-proxy-readout').textContent = 'Sync: '+ (status.sync? 'yes':'no') +
      ' · Local SNR: '+ snr +' · Offset: '+ offset;
}

function freedv_diagnostics_link_html()
{
   if (!freedv_is_local_page()) return '';
   return ' &middot; '+ w3_link('id-freedv-diagnostics-link w3-small',
      'http://freedv-decoder.local:8076/', 'Decoder diagnostics (LAN)');
}

function freedv_update_reporter_frequencies(value)
{
   var selected = freedv_calling_entries()[freedv.calling_index];
   value = value || '-';
   if (value == freedv.reporter_frequency_value) {
      if (w3_el('id-freedv-live-note'))
         freedv_text('id-freedv-live-note', freedv_reporter_frequency_note());
      return;
   }
   freedv.reporter_frequency_value = value;
   var seen = {};
   var entries = [];
   if (value && value != '-') {
      value.split(';').forEach(function(raw) {
         var fields = raw.split(':');
         var hz = +fields[0];
         var tx = fields.length == 3 && /^[A-Z0-9/]{1,31}$/.test(fields[1]) && /^[A-Z0-9]{1,15}$/.test(fields[2]);
         var key = tx? raw:String(hz);
         if (!isFinite(hz) || hz < 100000 || hz > 100000000000 || seen[key]) return;
         seen[key] = true;
         var kHz = hz / 1000;
         var sideband = freedv_sideband_for_frequency(kHz);
         var band = freedv_band_for_frequency(kHz);
         entries.push({
            label: (tx? '[TX] '+ fields[1] +' · '+ fields[2] +' · ':'[Reporter live] ') + (band? band +' - ':'') +
               (kHz / 1000).toFixed(kHz < 10000? 4:3) +' MHz '+ sideband.toUpperCase(),
            kHz: kHz,
            sideband: sideband,
            reporter: true,
            transmitting: tx,
            mode: tx? fields[2]:null
         });
      });
   }
   entries.sort(function(a, b) { return (+b.transmitting - +a.transmitting) || a.kHz - b.kHz; });
   freedv.reporter_frequencies = entries;
   freedv.calling_index = 0;
   if (selected && selected.kHz) {
      var updated = freedv_calling_entries();
      for (var i = 1; i < updated.length; i++) {
         if (updated[i].kHz == selected.kHz && updated[i].label == selected.label) {
            freedv.calling_index = i;
            break;
         }
      }
   }
   if (w3_el('id-freedv-calling-container'))
      w3_innerHTML('id-freedv-calling-container', freedv_calling_select_html());
   if (w3_el('id-freedv-live-note'))
      freedv_text('id-freedv-live-note', freedv_reporter_frequency_note());
}

function freedv_refresh_reporter_frequencies()
{
   ext_send('SET freedv_reporter_refresh');
}

function freedv_reporter_load_identity()
{
   freedv.reporter_callsign = String(kiwi_storeRead('freedv_reporter_callsign') || '').
      trim().toUpperCase();
   freedv.reporter_grid = String(kiwi_storeRead('freedv_reporter_grid') || '').
      trim().toUpperCase();
   freedv.reporter_message = String(kiwi_storeRead('freedv_reporter_message') || '').
      trim().slice(0, 128);
   // Consent is deliberately per page visit. A saved identity never silently
   // publishes a listener on FreeDV Reporter.
   freedv.reporter_opt_in = false;
}

function freedv_reporter_identity_valid()
{
   var callsign = String(freedv.reporter_callsign || '').trim().toUpperCase();
   var grid = String(freedv.reporter_grid || '').trim().toUpperCase();
   var call_re = /^(([A-Z0-9]+\/)?[A-Z0-9]{1,3}[0-9][A-Z0-9]*[A-Z](\/[A-Z0-9]+)?)$/;
   var grid_re = /^[A-R]{2}[0-9]{2}([A-X]{2})?$/;
   return call_re.test(callsign) && grid_re.test(grid);
}

function freedv_reporter_commit_identity()
{
   var call_element = w3_el('freedv.reporter_callsign');
   var grid_element = w3_el('freedv.reporter_grid');
   var message_element = w3_el('freedv.reporter_message');
   if (call_element)
      freedv.reporter_callsign = String(call_element.value || '').trim().toUpperCase();
   if (grid_element)
      freedv.reporter_grid = String(grid_element.value || '').trim().toUpperCase();
   if (message_element)
      freedv.reporter_message = String(message_element.value || '').trim().slice(0, 128);
   if (call_element) call_element.value = freedv.reporter_callsign;
   if (grid_element) grid_element.value = freedv.reporter_grid;
   if (message_element) message_element.value = freedv.reporter_message;
   kiwi_storeWrite('freedv_reporter_callsign', freedv.reporter_callsign);
   kiwi_storeWrite('freedv_reporter_grid', freedv.reporter_grid);
   kiwi_storeWrite('freedv_reporter_message', freedv.reporter_message);
}

function freedv_reporter_requested()
{
   return freedv.reporter_enabled && freedv.reporter_opt_in &&
      freedv_reporter_identity_valid() && !freedv.testing;
}

function freedv_start_command()
{
   // Re-read the DOM so a listener who types and immediately presses Start
   // cannot race the Kiwi input helper's deferred change callback.
   freedv_reporter_commit_identity();
   var requested = freedv_reporter_requested();
   return 'SET freedv_start=1 mode='+ freedv.mode +
      ' reporter='+ (requested? 1:0) +
      ' call='+ (requested? freedv.reporter_callsign:'-') +
      ' grid='+ (requested? freedv.reporter_grid:'-') +
      ' msg='+ (requested && freedv.reporter_message?
         encodeURIComponent(freedv.reporter_message):'-');
}

function freedv_reporter_restart_if_running()
{
   if (freedv.running && !freedv.testing) ext_send(freedv_start_command());
   freedv_update_reporter_state();
}

function freedv_reporter_callsign_cb(path, value)
{
   freedv.reporter_callsign = String(value || '').trim().toUpperCase();
   kiwi_storeWrite('freedv_reporter_callsign', freedv.reporter_callsign);
   var element = w3_el(path);
   if (element) element.value = freedv.reporter_callsign;
   freedv_reporter_restart_if_running();
}

function freedv_reporter_grid_cb(path, value)
{
   freedv.reporter_grid = String(value || '').trim().toUpperCase();
   kiwi_storeWrite('freedv_reporter_grid', freedv.reporter_grid);
   var element = w3_el(path);
   if (element) element.value = freedv.reporter_grid;
   freedv_reporter_restart_if_running();
}

function freedv_reporter_message_cb(path, value)
{
   freedv.reporter_message = String(value || '').trim().slice(0, 128);
   kiwi_storeWrite('freedv_reporter_message', freedv.reporter_message);
   var element = w3_el(path);
   if (element) element.value = freedv.reporter_message;
   freedv_reporter_restart_if_running();
}

function freedv_reporter_opt_in_cb(path, checked, first)
{
   freedv_reporter_commit_identity();
   freedv.reporter_opt_in = !!checked;
   if (!first) freedv_reporter_restart_if_running();
   else freedv_update_reporter_state();
}

function freedv_filter_key()
{
   return freedv.filter_keys[freedv.filter_index] || 'flat';
}

function freedv_filter_guard_hz()
{
   var key = freedv_filter_key();
   if (key == 'flat') return -1;
   if (key == 'tight') return 50;
   if (key == 'wide') return 350;
   return 200;
}

function freedv_filter_label()
{
   var key = freedv_filter_key();
   return key == 'flat'? 'flat recommended':key;
}

function freedv_receiver_profile(mode, freq_kHz, guard_hz)
{
   guard_hz = isFinite(+guard_hz)? +guard_hz:-1;
   var p = {
      mode: mode,
      sideband: freedv_sideband_for_frequency(freq_kHz),
      nominal_hz: 0,
      low: 300,
      high: 3000,
      guard_hz: Math.max(0, guard_hz),
      filter_label: freedv_filter_label(),
      note: ''
   };

   var widths = {
      '1600': 1125,
      '700C': 1500,
      '700D': 1000,
      '700E': 1500,
      '800XA': 2000,
      'RADEV1': 1500
   };
   p.nominal_hz = widths[mode] || 0;

   if (p.nominal_hz && guard_hz >= 0) {
      p.low = Math.max(300,
         Math.floor((1500 - p.nominal_hz/2 - guard_hz) / 25) * 25);
      p.high = Math.min(5700,
         Math.ceil((1500 + p.nominal_hz/2 + guard_hz) / 25) * 25);
   } else if (mode == '2400A') {
      // 2400A is a 5 kHz VHF SDR waveform. The Kiwi's 12 kHz SSB path can
      // expose a wide integration filter, but still lacks the required
      // 48 kHz modem path and is not claimed as live-RF ready.
      p.nominal_hz = 5000;
      p.low = 300;
      p.high = 5700;
      p.note = 'integration only';
   } else if (mode == '2400B') {
      // Upstream tests 2400B through a 300-3000 Hz audio path, after an FM
      // receiver. The current Kiwi transport has no FM/48 kHz modem path.
      p.low = 300;
      p.high = 3000;
      p.note = 'analog FM audio (integration only)';
   }
   return p;
}

function freedv_receiver_profile_text(p)
{
   var low = p.sideband == 'lsb'? -p.high : p.low;
   var high = p.sideband == 'lsb'? -p.low : p.high;
   var occupied = p.nominal_hz?
      (p.nominal_hz / 1000).toFixed(3).replace(/0+$/, '').replace(/\.$/, '') +
      ' kHz signal; ' : '';
   return p.sideband.toUpperCase() +'; '+ occupied +'filter '+ low +' to '+ high +' Hz' +
      (p.nominal_hz? '; '+ p.filter_label:'') +
      (p.note? '; '+ p.note:'');
}

function freedv_apply_receiver_profile()
{
   var p = freedv_receiver_profile(freedv.mode, +ext_get_freq_kHz(),
      freedv_filter_guard_hz());
   freedv.receiver_profile = p;
   if (ext_get_mode() != p.sideband) ext_set_mode(p.sideband);
   // ext_set_passband() mirrors positive audio limits into negative
   // frequencies automatically when the selected demodulator is LSB.
   ext_set_passband(p.low, p.high);
   var el = w3_el('id-freedv-radio');
   if (el) freedv_text('id-freedv-radio', freedv_receiver_profile_text(p));
}

function freedv_filter_reset()
{
   freedv_apply_receiver_profile();
}

function freedv_force_noise_filter_off()
{
   if (freedv.noise_filter_forced || typeof noise_filter == 'undefined') return;
   freedv.saved_noise_filter = {
      algo: +noise_filter.algo,
      denoise: +noise_filter.denoise,
      autonotch: +noise_filter.autonotch,
      stored_algo: kiwi_storeRead('last_nr_algo')
   };
   noise_filter.algo = noise_filter.NR_OFF;
   snd_send('SET nr algo='+ noise_filter.NR_OFF);
   w3_select_value('nr_algo', noise_filter.NR_OFF, { all:1 });
   if (typeof noise_filter_controls_refresh == 'function')
      noise_filter_controls_refresh();
   freedv.noise_filter_forced = true;
   if (w3_el('id-freedv-clean'))
      freedv_text('id-freedv-clean', 'noise filter off (saved)');
}

function freedv_restore_noise_filter()
{
   if (!freedv.noise_filter_forced || !freedv.saved_noise_filter ||
       typeof noise_filter == 'undefined') return;
   var saved = freedv.saved_noise_filter;
   noise_filter.algo = saved.algo;
   noise_filter.denoise = saved.denoise;
   noise_filter.autonotch = saved.autonotch;
   snd_send('SET nr algo='+ noise_filter.algo);
   w3_select_value('nr_algo', noise_filter.algo, { all:1 });
   if (noise_filter.algo != noise_filter.NR_OFF &&
       typeof noise_filter_send == 'function') {
      noise_filter_send(noise_filter.NR_DENOISE);
      noise_filter_send(noise_filter.NR_AUTONOTCH);
   }
   if (saved.stored_algo == null) kiwi_storeDelete('last_nr_algo');
   else kiwi_storeWrite('last_nr_algo', saved.stored_algo);
   if (typeof noise_filter_controls_refresh == 'function')
      noise_filter_controls_refresh();
   freedv.saved_noise_filter = null;
   freedv.noise_filter_forced = false;
}

function freedv_force_uncompressed_audio()
{
   if (freedv.audio_comp_forced) return;
   freedv.saved_audio_comp = ext_get_audio_comp();
   // John’s return-audio path requires linear PCM, not browser ADPCM state.
   ext_set_audio_comp(false, true);
   freedv.audio_comp_forced = true;
}

function freedv_restore_audio_compression()
{
   if (!freedv.audio_comp_forced) return;
   ext_set_audio_comp(freedv.saved_audio_comp, true);
   freedv.audio_comp_forced = false;
}

function FreeDV_main()
{
   ext_switch_to_client(freedv.ext_name, freedv.first_time, freedv_recv);
   if (!freedv.first_time) freedv_controls_setup();
   freedv.first_time = false;
}

function freedv_recv(data)
{
   var firstChars = arrayBufferToStringLen(data, 3);
   if (firstChars == 'DAT') return;
   var stringData = arrayBufferToString(data).substring(4);
   stringData.split(' ').forEach(function(token) {
      if (!token) return;
      var equals = token.indexOf('=');
      var name = equals < 0? token : token.substring(0, equals);
      var value = equals < 0? '' : token.substring(equals + 1);
      switch (name) {
         case 'rade_enabled':
            freedv.rade_enabled = (+value != 0);
            freedv.modes = freedv.legacy_modes.slice();
            if (freedv.rade_enabled) freedv.modes.push('RADEV1');
            freedv_update_test_button();
            break;
         case 'reporter_enabled':
            freedv.reporter_enabled = (+value != 0);
            w3_disable('freedv.reporter_opt_in', !freedv.reporter_enabled);
            freedv_update_reporter_state();
            break;
         case 'radev2_enabled':
            freedv.radev2_enabled = (+value != 0);
            if (freedv.radev2_enabled && freedv.modes.indexOf('RADEV2') < 0) freedv.modes.push('RADEV2');
            break;
         case 'test_radev2_available':
            freedv.test_radev2_available = (+value != 0);
            freedv_update_test_button();
            break;
         case 'reporter_freqs':
            freedv_update_reporter_frequencies(value);
            break;
         case 'ready':
            if (freedv.modes.indexOf(freedv.mode) < 0) freedv.mode = '700D';
            freedv_controls_setup();
            break;
         case 'test_available':
            freedv.test_available = (+value != 0);
            freedv.test_700d_available = freedv.test_available;
            freedv_update_test_button();
            break;
         case 'test_700d_available':
            freedv.test_700d_available = (+value != 0);
            freedv.test_available = freedv.test_700d_available;
            freedv_update_test_button();
            break;
         case 'test_rade_available':
            freedv.test_rade_available = (+value != 0);
            freedv_update_test_button();
            break;
         case 'state':
            if (freedv.testing && value == 'test-signal-running')
               freedv_test_mark_armed();
            freedv_text('id-freedv-state',
               value == 'stopped' && freedv.last_test_result? freedv.last_test_result : value);
            break;
         case 'have_rtn_snd':
            if (freedv.testing) freedv.test_audio = true;
            freedv_text('id-freedv-state', 'decoded audio');
            break;
         case 'test_pct':
            if (+value > 0) freedv_test_mark_progress();
            freedv_text('id-freedv-test-progress', value +'%');
            break;
         case 'test_done':
            freedv_clear_test_timers();
            var passed = freedv.test_synced && freedv.test_audio;
            freedv.last_test_result = passed? 'test passed':'test failed';
            freedv_stop_ui(true);
            freedv_text('id-freedv-state', freedv.last_test_result);
            freedv_text('id-freedv-error', passed? '':
               'The reference signal did not produce synchronized decoded audio.');
            break;
         case 'status_json':
            var status = kiwi_JSON_parse('FreeDV status', decodeURIComponent(value));
            if (!status || status.type != 'status') break;
            freedv_proxy_diagnostics(status);
            freedv.generation = status.generation || 0;
            if (freedv.testing && status.state == 'running')
               freedv_test_mark_armed();
            freedv_text('id-freedv-state', status.state || 'running');
            freedv_text('id-freedv-backend', status.backend || 'external');
            freedv_text('id-freedv-sync', status.sync? 'yes':'no');
            if (freedv.testing && +status.decoded_frames > 0) {
               // Returned PCM is emitted only while Codec2 reports sync. Use
               // the per-session counter so a short sync interval cannot fall
               // between the 250 ms status updates and produce a false fail.
               freedv.test_synced = true;
               freedv.test_audio = true;
            }
            freedv_text('id-freedv-snr', isFinite(+status.snr)? (+status.snr).toFixed(1) +' dB':'-- dB');
            freedv_text('id-freedv-foff', isFinite(+status.frequency_offset)?
               (+status.frequency_offset).toFixed(1) +' Hz':'-- Hz');
            freedv_text('id-freedv-text', ((status.callsign || '') +' '+ (status.text || '')).trim());
            freedv_text('id-freedv-dropped', status.dropped || 0);
            freedv_update_reporter_state(status.reporter);
            if (status.error) freedv_text('id-freedv-error', status.error);
            break;
         case 'error':
            freedv_stop_ui(true);
            freedv_text('id-freedv-state', 'error');
            freedv_text('id-freedv-error', decodeURIComponent(value));
            break;
      }
   });
}

function freedv_controls_setup()
{
   if (ext_nom_sample_rate() != 12000) {
      var unsupported = w3_div('id-freedv-controls w3-text-white',
         w3_div('w3-medium w3-text-aqua', '<b>FreeDV v0.1.48 receive decoder</b>'),
         w3_div('w3-margin-T-8 w3-text-red', 'FreeDV requires a Kiwi configured for 12 kHz audio channels.'));
      ext_panel_show(unsupported, null, null);
      ext_set_controls_width_height(420, 120);
      return;
   }
   if (!freedv.saved_setup) {
      freedv.saved_setup = ext_save_setup();
      freedv.saved_passband = ext_get_passband();
      freedv_reporter_load_identity();
   }
   var initial_profile = freedv_receiver_profile(freedv.mode, +ext_get_freq_kHz(),
      freedv_filter_guard_hz());
   var controls = w3_div('id-freedv-controls w3-text-white',
      w3_div('id-freedv-intro',
         w3_div('w3-medium w3-text-aqua', '<b>FreeDV v0.1.48 receive decoder</b>'),
         w3_div('w3-small', 'External decoder via Kiwi camper return-audio transport'),
         w3_div('w3-small w3-text-light-grey', 'Built with ',
            w3_link('', 'https://freedv.org/', 'FreeDV'),
            ' open-source digital voice, Codec2 and RADE.')),
      w3_div('id-freedv-scroll',
      w3_div('id-freedv-primary',
         w3_inline('id-freedv-actions/w3-margin-right',
            w3_select('w3-text-red', 'Mode', '', 'freedv.mode', freedv.modes.indexOf(freedv.mode),
               freedv.modes, 'freedv_mode_cb'),
            w3_button('id-freedv-start w3-green w3-margin-T-8', 'Start', 'freedv_start_cb'),
            w3_button('id-freedv-test w3-aqua w3-margin-T-8',
               freedv_selected_test_mode() == 'RADEV1'? 'Test RADE':'Test 700D',
               'freedv_test_cb')),
         w3_div('id-freedv-manual-row',
            w3_input('id-freedv-manual/w3-label-not-bold/|size=18',
               'Manual frequency', 'freedv.manual_frequency', freedv.manual_frequency,
               'freedv_manual_frequency_cb', '14.236 MHz or 14236 kHz'),
            w3_button('id-freedv-manual-tune w3-blue', 'Tune', 'freedv_manual_tune_cb')),
         w3_div('id-freedv-calling-container', freedv_calling_select_html()),
         w3_div('id-freedv-live-note w3-small w3-text-light-grey',
            'Loading currently advertised Reporter frequencies...'),
         '<details class="id-freedv-advanced"><summary>Receive settings</summary>'+
         w3_select('id-freedv-filter w3-text-red', 'Receiver filter', '',
            'freedv.filter_index', freedv.filter_index, freedv.filter_modes,
            'freedv_filter_cb'),
         w3_div('id-freedv-filter-note w3-small w3-text-light-grey',
            'Flat is recommended; overrides narrow the modem passband. See Help.')+ '</details>',
         '<details class="id-freedv-reporter-details"><summary>Reporter identity and message</summary>'+
         w3_div('id-freedv-reporter-identity',
            w3_inline('id-freedv-reporter-inputs/w3-margin-between-8',
               w3_input('id-freedv-reporter-call/w3-label-not-bold/|size=12',
                  'Your callsign', 'freedv.reporter_callsign', freedv.reporter_callsign,
                  'freedv_reporter_callsign_cb', 'ZL2ABC'),
               w3_input('id-freedv-reporter-grid/w3-label-not-bold/|size=8',
                  'Your locator', 'freedv.reporter_grid', freedv.reporter_grid,
                  'freedv_reporter_grid_cb', 'RF80AA'),
               w3_checkbox('id-freedv-reporter-opt/w3-label-inline w3-label-not-bold/',
                  'Report this receive session', 'freedv.reporter_opt_in', false,
                  'freedv_reporter_opt_in_cb')),
            w3_input('id-freedv-reporter-message/w3-label-not-bold/|size=42 maxlength=128',
               'Reporter message (optional)', 'freedv.reporter_message',
               freedv.reporter_message, 'freedv_reporter_message_cb',
               'e.g. Listening via KiwiSDR'),
            w3_div('id-freedv-reporter-privacy w3-small w3-text-light-grey',
               'Saved in this browser. Select the checkbox to publish this session.'))+ '</details>'),
      w3_div('id-freedv-detail-grid',
         w3_div('id-freedv-radio-info',
            w3_div('w3-small', 'Reference: ',
               w3_div('id-freedv-test-progress w3-show-inline', 'ready')),
            w3_div('w3-small', 'DSP: ',
               w3_div('id-freedv-clean w3-show-inline', 'noise filter off (saved)')),
            w3_div('w3-small', 'Receiver: ',
               w3_div('id-freedv-radio w3-show-inline', freedv_receiver_profile_text(initial_profile)))),
         w3_div('id-freedv-status',
            w3_div('', 'State: ', w3_div('id-freedv-state w3-show-inline', 'stopped')),
            w3_div('', 'Backend: ', w3_div('id-freedv-backend w3-show-inline', 'external')),
            w3_div('', 'Sync: ', w3_div('id-freedv-sync w3-show-inline', 'no')),
            w3_div('', 'SNR: ', w3_div('id-freedv-snr w3-show-inline', '-- dB')),
            w3_div('', 'Offset: ', w3_div('id-freedv-foff w3-show-inline', '-- Hz')),
            w3_div('', 'Callsign/text: ', w3_div('id-freedv-text w3-show-inline', '')),
            w3_div('id-freedv-reporter-row', 'Reporter: ',
               w3_div('id-freedv-reporter w3-show-inline',
                  freedv.reporter_enabled? 'off (listener opt-in)':'disabled by owner')))),
      w3_div('id-freedv-footer',
         '<details id="id-freedv-proxy-diagnostics" class="id-freedv-proxy-diagnostics">' +
         '<summary>Read-only diagnostics (via Kiwi)</summary>' +
         '<div id="id-freedv-proxy-readout">Start decoding to view signal diagnostics.</div>' +
         '<canvas id="id-freedv-proxy-canvas" width="512" height="200" aria-label="Receive audio spectrum and waterfall"></canvas>' +
         '<div class="w3-small">Audio band, not RF/IQ. Local SNR; no recording or station controls.</div></details>',
         w3_div('w3-small', 'Dropped frames: ',
            w3_div('id-freedv-dropped w3-show-inline', '0'),
            freedv_diagnostics_link_html()),
         w3_div('id-freedv-error w3-small w3-text-red'))));
   ext_panel_show(controls, null, null);
   ext_set_controls_width_height(540, 620);
   freedv_update_test_button();
   w3_disable('freedv.reporter_opt_in', !freedv.reporter_enabled);
   freedv_force_noise_filter_off();
   freedv_apply_receiver_profile();
   ext_send('SET freedv_setup');
   freedv_refresh_reporter_frequencies();
   if (freedv.reporter_frequency_timer) clearInterval(freedv.reporter_frequency_timer);
   freedv.reporter_frequency_timer = setInterval(freedv_refresh_reporter_frequencies, 30000);
}

function freedv_tune_frequency(freq_kHz, sideband, label)
{
   var range = ext_get_freq_range();
   if (freq_kHz < range.lo_kHz || freq_kHz > range.hi_kHz) {
      freedv_text('id-freedv-error',
         label +' is outside this Kiwi\'s configured frequency range. ' +
         'QO-100 requires a suitable downconverter/transverter frequency offset in Kiwi Admin.');
      return false;
   }
   freedv_text('id-freedv-error', '');
   ext_tune(freq_kHz - range.offset_kHz, sideband, ext_zoom.CUR);
   freedv_apply_receiver_profile();
   return true;
}

function freedv_parse_manual_frequency(value)
{
   var match = String(value || '').trim().toLowerCase().match(
      /^([0-9]+(?:\.[0-9]+)?)\s*(mhz|khz|hz)?$/);
   if (!match) return NaN;
   var frequency = +match[1];
   var unit = match[2] || (frequency < 1000? 'mhz':'khz');
   if (unit == 'mhz') return frequency * 1000;
   if (unit == 'hz') return frequency / 1000;
   return frequency;
}

function freedv_manual_frequency_cb(path, value)
{
   freedv.manual_frequency = value;
}

function freedv_manual_tune_cb()
{
   if (freedv.testing) return;
   var element = w3_el('freedv.manual_frequency');
   var value = element? element.value:freedv.manual_frequency;
   var freq_kHz = freedv_parse_manual_frequency(value);
   if (!isFinite(freq_kHz) || freq_kHz <= 0) {
      freedv_text('id-freedv-error',
         'Enter a frequency such as 14.236 MHz, 14236 kHz or 14236000 Hz.');
      return;
   }
   var sideband = freedv_sideband_for_frequency(freq_kHz);
   if (freedv_tune_frequency(freq_kHz, sideband, 'The manual frequency')) {
      freedv.manual_frequency = (freq_kHz / 1000).toFixed(freq_kHz < 10000? 4:3) +' MHz';
      if (element) element.value = freedv.manual_frequency;
      freedv.calling_index = 0;
      w3_select_value('freedv.calling_index', 0);
   }
}

function freedv_calling_frequency_cb(path, index, first)
{
   if (first || freedv.testing) return;
   index = +index;
   var entry = freedv_calling_entries()[index];
   if (!entry || !entry.kHz) return;

   if (!freedv_tune_frequency(entry.kHz, entry.sideband, entry.label)) {
      freedv.calling_index = 0;
      w3_select_value(path, 0);
      return;
   }

   freedv.calling_index = index;
   if (entry.transmitting && entry.mode && freedv.modes.indexOf(entry.mode) >= 0) {
      w3_select_value('freedv.mode', freedv.modes.indexOf(entry.mode));
      freedv_mode_cb('freedv.mode', freedv.modes.indexOf(entry.mode), false);
   }
}

function freedv_mode_cb(path, index, first)
{
   if (first || freedv.testing) return;
   freedv.mode = freedv.modes[+index];
   freedv_filter_reset();
   freedv_update_test_button();
   if (freedv.running) ext_send(freedv_start_command());
}

function freedv_filter_cb(path, index, first)
{
   if (first) return;
   freedv.filter_index = +index;
   freedv_apply_receiver_profile();
}

function freedv_start_cb()
{
   if (freedv.running) freedv_stop_ui(true);
   else freedv_start_ui(false);
}

function freedv_selected_test_mode()
{
   return freedv.mode == 'RADEV2'? 'RADEV2':freedv.mode == 'RADEV1'? 'RADEV1':'700D';
}

function freedv_test_available_for_mode(mode)
{
   if (mode == 'RADEV2') return freedv.test_radev2_available;
   return mode == 'RADEV1'? freedv.test_rade_available:freedv.test_700d_available;
}

function freedv_update_test_button()
{
   if (!w3_el('id-freedv-test') || freedv.testing) return;
   var mode = freedv_selected_test_mode();
   w3_button_text('id-freedv-test', freedv_test_button_label(),
      'w3-aqua', 'w3-red');
   w3_disable('id-freedv-test', !freedv_test_available_for_mode(mode));
}

function freedv_test_button_label()
{
   var mode = freedv_selected_test_mode();
   return mode == 'RADEV2'? 'Test RADEv2':mode == 'RADEV1'? 'Test RADE':'Test 700D';
}

function freedv_start_ui(testing)
{
   freedv.running = true;
   freedv.testing = testing;
   freedv.test_synced = false;
   freedv.test_audio = false;
   freedv.test_armed = false;
   freedv.test_mode = testing? freedv_selected_test_mode():freedv.mode;
   freedv.last_test_result = '';
   w3_button_text('id-freedv-start', 'Stop');
   w3_button_text('id-freedv-test', testing? 'Stop test':freedv_test_button_label(),
      testing? 'w3-red':'w3-aqua', testing? 'w3-aqua':'w3-red');
   w3_disable('id-freedv.mode', testing);
   w3_disable('id-freedv.calling_index', testing);
   w3_disable('id-freedv.filter_index', testing);
   freedv_text('id-freedv-error', '');
   freedv_text('id-freedv-test-progress', testing? '0%':'ready');
   freedv_update_reporter_state();
   freedv_force_uncompressed_audio();
   freedv_apply_receiver_profile();
   if (!testing && freedv.reporter_opt_in && !freedv_reporter_identity_valid())
      freedv_text('id-freedv-error',
         'Decoding started without Reporter. Enter a valid amateur callsign and 4- or 6-character Maidenhead locator.');
   ext_send(testing? 'SET freedv_test=1 mode='+ freedv.mode : freedv_start_command());
   if (testing) {
      freedv_clear_test_timers();
      freedv.test_arm_timer = setTimeout(function() {
         if (!freedv.testing) return;
         freedv.last_test_result = 'test failed';
         freedv_stop_ui(true);
         freedv_text('id-freedv-state', freedv.last_test_result);
         freedv_text('id-freedv-error',
            'The decoder did not arm the reference signal within 15 seconds. Please retry; if it repeats, check decoder health.');
      }, 15000);
   }
}

function freedv_test_mark_armed()
{
   if (!freedv.testing || freedv.test_armed) return;
   freedv.test_armed = true;
   if (freedv.test_arm_timer) clearTimeout(freedv.test_arm_timer);
   freedv.test_arm_timer = null;
   freedv_text('id-freedv-test-progress', 'armed');
   freedv.test_progress_timer = setTimeout(function() {
      if (!freedv.testing) return;
      freedv.last_test_result = 'test failed';
      freedv_stop_ui(true);
      freedv_text('id-freedv-state', freedv.last_test_result);
      freedv_text('id-freedv-error',
         'The decoder armed, but Kiwi reference audio did not start within 5 seconds. Please retry; if it repeats, check Kiwi audio health.');
   }, 5000);
}

function freedv_test_mark_progress()
{
   if (freedv.test_progress_timer) clearTimeout(freedv.test_progress_timer);
   freedv.test_progress_timer = null;
}

function freedv_clear_test_timers()
{
   if (freedv.test_arm_timer) clearTimeout(freedv.test_arm_timer);
   if (freedv.test_progress_timer) clearTimeout(freedv.test_progress_timer);
   freedv.test_arm_timer = null;
   freedv.test_progress_timer = null;
}

function freedv_update_reporter_state(status)
{
   var value;
   if (!freedv.reporter_enabled) value = 'disabled by owner';
   else if (freedv.testing) value = 'off (test excluded)';
   else if (!freedv.reporter_opt_in) value = 'off (listener opt-in)';
   else if (!freedv_reporter_identity_valid()) value = 'off (enter callsign/locator)';
   else if (!freedv.running)
      value = 'ready as '+ freedv.reporter_callsign +' ('+ freedv.reporter_grid +')';
   else value = (!status || status == 'disabled')? 'connecting':status;
   if (w3_el('id-freedv-reporter')) freedv_text('id-freedv-reporter', value);
}

function freedv_stop_ui(send_stop)
{
   freedv_clear_test_timers();
   if (send_stop) ext_send('SET freedv_stop');
   freedv.running = false;
   freedv.testing = false;
   w3_button_text('id-freedv-start', 'Start');
   freedv_update_test_button();
   w3_disable('id-freedv.mode', false);
   w3_disable('id-freedv.calling_index', false);
   w3_disable('id-freedv.filter_index', false);
   freedv_apply_receiver_profile();
   freedv_update_reporter_state();
   freedv_restore_audio_compression();
}

function freedv_test_cb()
{
   if (freedv.testing) {
      freedv_stop_ui(true);
      freedv_text('id-freedv-state', 'stopped');
      return;
   }
   var test_mode = freedv_selected_test_mode();
   if (!freedv_test_available_for_mode(test_mode)) {
      freedv_text('id-freedv-error',
         test_mode +' reference signal is not installed on this Kiwi.');
      return;
   }
   if (freedv.running) ext_send('SET freedv_stop');
   // RADEV1 has its own deterministic waveform. Every legacy selection uses
   // the established 700D reference so the legacy pass/fail stays comparable.
   freedv.mode = test_mode;
   w3_select_value('freedv.mode', freedv.modes.indexOf(freedv.mode));
   freedv_start_ui(true);
}

function FreeDV_environment_changed(changed)
{
   if (!freedv.saved_setup) return;
   if (changed.freq || changed.mode) {
      freedv_filter_reset();
      if (freedv.running) freedv_text('id-freedv-state', 'retuning');
   }
}

function FreeDV_blur()
{
   if (freedv.reporter_frequency_timer) clearInterval(freedv.reporter_frequency_timer);
   freedv.reporter_frequency_timer = null;
   ext_send('SET freedv_close');
   freedv_stop_ui(false);
   freedv.generation = 0;
   freedv_restore_noise_filter();
   if (freedv.saved_setup) ext_restore_setup(freedv.saved_setup);
   if (freedv.saved_passband)
      ext_set_passband(freedv.saved_passband.low, freedv.saved_passband.high);
   freedv.saved_setup = null;
   freedv.saved_passband = null;
}

function FreeDV_help(show)
{
   if (show) {
      var calling_help = freedv.calling_frequencies.slice(1).map(function(entry) {
         return entry.label;
      }).join('<br>');
      var s =
         '<b>Choose the same mode as the transmitting station.</b> The modes are not ' +
         'automatically interchangeable. If the mode is unknown, 700D is the usual ' +
         'starting point for weak-signal HF operation.<br><br>' +

         '<b>1600 - legacy HF voice</b><br>' +
         'About 1.1 kHz wide. Low latency and comparatively easy to tune, but it needs ' +
         'a stronger signal and handles fading less well than the 700D/700E modes.<br><br>' +

         '<b>700C - fast HF voice</b><br>' +
         'About 1.5 kHz wide with quick 40 ms frames and no forward error correction. ' +
         'Good for a solid signal when fast synchronization and low latency matter; ' +
         'not the best weak-signal choice.<br><br>' +

         '<b>700D - weak-signal HF voice (recommended starting mode)</b><br>' +
         'About 1.0 kHz wide with strong LDPC error correction. It works at the lowest ' +
         'SNR of these legacy modes, but has more latency and should be tuned carefully ' +
         '(roughly within +/-60 Hz for acquisition).<br><br>' +

         '<b>700E - faster-fading HF voice</b><br>' +
         'About 1.5 kHz wide. Synchronizes faster and copes with faster fading better ' +
         'than 700D, at the cost of needing roughly 3 dB more signal.<br><br>' +

         '<b>2400A - VHF/UHF SDR 4FSK</b><br>' +
         'A roughly 5 kHz-wide constant-envelope waveform requiring a 48 kHz modem ' +
         'sample path. It is selectable for integration testing, but is <b>not yet ' +
         'live-RF ready</b> in this Kiwi 12 kHz HF/USB receive path.<br><br>' +

         '<b>2400B - VHF/UHF through analog FM</b><br>' +
         'Designed to pass through ordinary FM radios and also requires a 48 kHz modem ' +
         'path plus FM demodulation. It is selectable for integration testing, but is ' +
         '<b>not yet live-RF ready</b> in the current Kiwi path.<br><br>' +

         '<b>800XA - low-rate 4FSK</b><br>' +
         'About 2.0 kHz wide, constant envelope and without forward error correction. ' +
         'Use it only for a matching 800XA transmission. This mode has no text side ' +
         'channel, so callsign text may remain blank.<br><br>' +

         '<b>RADEV1 - neural HF voice codec (experimental)</b><br>' +
         'RADE v1 is a receive-only neural speech waveform decoded on the external ' +
         'decoder guest using the portable RADE implementation and FARGAN speech ' +
         'synthesis. It is about 1.5 kHz wide, accepts 8 kHz modem audio and produces ' +
         '16 kHz decoded speech. It targets intelligible speech around -2 dB SNR and ' +
         'has no conventional SNR squelch, so audio is passed only while the RADE modem ' +
         'reports synchronization. RADEV1 appears in the selector only when both the ' +
         'decoder service and the Kiwi administrator have enabled it. Treat it as ' +
         'experimental until live-RF interoperability testing is complete.<br><br>' +

         '<b>Receiver filter</b><br>' +
         'This is the Kiwi SSB audio passband sent to the external decoder; it is ' +
         '<b>not</b> another codec and it does not tune the receiver. ' +
         '<b>Flat (recommended)</b> sends 300 to 3000 Hz audio (mirrored for LSB), ' +
         'which gives the FreeDV modem its normal acquisition bandwidth. ' +
         '<b>Mode +350 Hz</b>, <b>Mode +200 Hz</b> and <b>Mode +50 Hz</b> use the ' +
         'documented occupied bandwidth for the selected mode plus that guard on ' +
         'each edge. +350 is the widest override and +50 the narrowest. Narrowing ' +
         'can reject a nearby interfering signal, but it can also remove modem ' +
         'energy and make synchronization or reacquisition worse. Leave this on ' +
         'Flat unless adjacent-channel interference gives a clear reason to change it.<br><br>' +

         '<b>Listening</b><br>' +
         'The extension follows the usual amateur voice convention: 160, 80 and 40 ' +
         'metres use LSB, 60 metres is the USB exception, and 10 MHz and above use USB. It changes ' +
         'sideband automatically when you retune. The recommended Flat profile uses a ' +
         '300 to 3000 Hz receive-audio path. FreeDV already contains tightly matched ' +
         'modem filters, so narrowing the Kiwi filter does not improve decoding and can ' +
         'make synchronization or reacquisition less reliable. Mode +350, +200 and +50 Hz ' +
         'profiles are retained as manual diagnostic overrides around each documented ' +
         'occupied bandwidth and 1500 Hz centre. The active sideband and filter are shown in ' +
         'the main panel. 2400A and 2400B remain integration-only because they require ' +
         'a VHF/FM 48 kHz receive path.<br><br>' +
         'Opening FreeDV temporarily turns off the Kiwi noise filter, denoiser and ' +
         'automatic notch path so analogue-speech processing cannot distort the modem ' +
         'waveform. The previous noise-filter selection is restored when FreeDV closes. ' +
         'The noise blanker is not changed.<br><br>' +
         'Press Start and wait for <i>Sync: yes</i>. While FreeDV is running, ordinary ' +
         'receiver noise is silenced and audio is heard only from synchronized FreeDV ' +
         'decoding. Press Stop or close the extension to restore normal Kiwi audio.<br><br>' +

         '<b>Calling frequencies</b><br>' +
         calling_help + '<br><br>' +
         'Enter an RF frequency in the panel\'s <b>Manual frequency</b> field using MHz, ' +
         'kHz or Hz, then press Tune. With no unit, values below 1000 are treated as MHz ' +
         'and larger values as kHz. This avoids needing the Kiwi\'s native frequency field. ' +
         'The Calling frequency list retains the common FreeDV frequencies and also adds ' +
         'frequencies currently advertised by connected FreeDV Reporter stations. Dynamic ' +
         'entries are marked <b>[Reporter live]</b>, refresh every 30 seconds and disappear ' +
         'when no station advertises them. Reporter outages never remove the static list. ' +
         'Both controls set LSB/USB automatically using the amateur voice convention. ' +
         'The 14.236 MHz 20 metre entry is marked as the most common. ' +
         'Selecting a frequency does not start decoding; choose the transmitted FreeDV ' +
         'mode and press Start. The QO-100 entry is available only when the Kiwi has a ' +
         'suitable downconverter/transverter frequency offset configured in Admin.<br><br>' +

         '<b>Test</b><br>' +
         'The button follows the selected codec: <b>Test RADE</b> uses a clean RADEV1 ' +
         'waveform when RADEV1 is selected; every legacy selection uses the established ' +
         '<b>Test 700D</b> reference. Both are generated from the BSD-licensed speech ' +
         'sample in the pinned FreeDV RADE C repository and pass through the normal Kiwi ' +
         'sound channel, external decoder and standard Kiwi return-audio path. After a ' +
         'short acquisition period, Sync should stay on and returned speech should be ' +
         'continuous. RADEV1 should sound more natural than 700D, but both remain low-rate ' +
         'digital voice codecs. A pass requires synchronization and returned decoded PCM. ' +
         'Test sessions are never sent to FreeDV Reporter.<br><br>' +

         '<b>If Test does not start</b><br>' +
         'KiwiSDR blocks all extensions while any receiver channel is using DRM. ' +
         'Close the DRM tab or change that channel out of DRM, then reopen FreeDV ' +
         'and press Test again. If Test arms but remains at zero percent, check the ' +
         'external decoder health and Kiwi connection shown in the diagnostics dashboard.<br><br>' +

         '<b>FreeDV Reporter</b><br>' +
         'The station selector lists currently advertised transmitters first, marked ' +
         '<b>[TX]</b> with callsign and codec. Selecting one tunes the receiver and selects ' +
         'its codec when enabled. Reporter TX state is advisory and can lag the RF signal.<br><br>' +
         '<b>RADEV2 (development)</b><br>' +
         'The official C implementation supports this development waveform. It requires ' +
         'a separate Kiwi Admin switch and decoder FREEDV_ENABLE_RADEV2 gate. Its waveform ' +
         'and API may change; V1 recordings are not V2 recordings. Test RADEv2 uses a ' +
         'separate waveform generated by the pinned official C library.<br><br>' +
         'Reporter is optional and RX-only. The Kiwi administrator can allow it, but ' +
         '<b>each listener reports under their own callsign and Maidenhead locator</b>. ' +
         'Enter your identity, select <b>Report this receive session</b>, then press Start. ' +
         'Your callsign and locator are saved only in this browser; the opt-in resets ' +
         'when the page closes and the identity is not copied into Kiwi configuration. ' +
         'The optional Reporter message is saved in the same browser and published with ' +
         'your receiving presence. When enabled, the callsign, locator and message are sent ' +
         'to FreeDV Reporter and become publicly visible. Only use an identity you are ' +
         'entitled to use and do not put private information in the message. Empty or invalid ' +
         'details leave decoding available but reporting off. The Kiwi owner\'s identity ' +
         'is never used as a fallback, public listener IP addresses are never reported, ' +
         'and Test sessions are deliberately excluded. During a normal Start the panel ' +
         'should move from connecting to online. Open the public ' +
         '<a href="https://qso.freedv.org/" target="_blank">FreeDV Reporter</a> ' +
         'to view your receiving presence and selected RX mode.<br><br>' +

         '<b>Decoder diagnostics</b><br>' +
         'When the Kiwi receiver is opened from the local network, the panel footer ' +
         'shows a <b>Decoder diagnostics (LAN)</b> link to the external decoder\'s ' +
         'read-only status dashboard. The link is intentionally hidden from public ' +
         'Kiwi reverse-proxy listeners because the dashboard is reachable only from ' +
         'the management LAN. The expandable <b>Read-only diagnostics (via Kiwi)</b> ' +
         'view works for internet listeners through the Kiwi reverse proxy. It shows ' +
         'the current decoder session\'s spectrum and waterfall, local SNR and offset. ' +
         'It does not connect your browser to the decoder or expose management controls. ' +
         'Start decoding to receive measurements; close the section to pause rendering.<br><br>' +

         '<b>More information</b><br>' +
         'Installation, architecture, mode notes, rollback guidance and current test ' +
         'status are in the ' +
         '<a href="https://github.com/smegoff/kiwisdr-freedv-extension" target="_blank">' +
         'KiwiSDR FreeDV Extension GitHub repository</a>.<br>' +
         'FreeDV mode specifications and operating information: ' +
         '<a href="https://freedv.org/" target="_blank">freedv.org</a>.<br>' +
         'The FreeDV-maintained RADE C repository includes an ' +
         '<a href="https://github.com/freedv/rade_c/blob/a36161bce0fb37daf3f4602344b095f6817dddb1/FDV_offair.wav" target="_blank">' +
         'off-air RADEV1 reference recording</a> for decoder comparisons.';
      confirmation_show_scrolling_content('FreeDV mode and controls guide', s, 760, 540);
   }
   return true;
}

function FreeDV_config_html()
{
   var decoder_ip = ext_get_cfg_param('freedv.decoder_ip', '192.168.10.145');
   var body = w3_divs('w3-container/w3-tspace-8',
      w3_input('', 'Decoder LAN address', 'freedv.decoder_ip', decoder_ip, 'w3_string_set_cfg_cb'),
      w3_switch_get_param('', 'RADEV1 off', 'RADEV1 on', 'freedv.rade_enabled', 0, 0,
         'w3_bool_set_cfg_cb'),
      w3_switch_get_param('', 'Experimental RADEV2 off', 'Experimental RADEV2 on', 'freedv.radev2_enabled', 0, 0,
         'w3_bool_set_cfg_cb'),
      w3_switch_get_param('', 'Listener Reporter off', 'Allow listener Reporter opt-in',
         'freedv.reporter_enabled', 0, 0,
         'w3_bool_set_cfg_cb'),
      w3_div('w3-small', 'Listeners enter their own callsign and Maidenhead locator in the receiver panel. '
         + 'The owner identity is not used as a fallback; reporting is off unless each browser explicitly opts in.'),
      w3_div('w3-small', 'The shared decoder secret is stored root-only and is never sent to browsers.'));
   ext_config_html(freedv, 'freedv', 'FreeDV', 'External FreeDV decoder', body);
}
