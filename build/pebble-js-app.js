/******/ (function(modules) { // webpackBootstrap
/******/ 	// The module cache
/******/ 	var installedModules = {};
/******/
/******/ 	// The require function
/******/ 	function __webpack_require__(moduleId) {
/******/
/******/ 		// Check if module is in cache
/******/ 		if(installedModules[moduleId])
/******/ 			return installedModules[moduleId].exports;
/******/
/******/ 		// Create a new module (and put it into the cache)
/******/ 		var module = installedModules[moduleId] = {
/******/ 			exports: {},
/******/ 			id: moduleId,
/******/ 			loaded: false
/******/ 		};
/******/
/******/ 		// Execute the module function
/******/ 		modules[moduleId].call(module.exports, module, module.exports, __webpack_require__);
/******/
/******/ 		// Flag the module as loaded
/******/ 		module.loaded = true;
/******/
/******/ 		// Return the exports of the module
/******/ 		return module.exports;
/******/ 	}
/******/
/******/
/******/ 	// expose the modules object (__webpack_modules__)
/******/ 	__webpack_require__.m = modules;
/******/
/******/ 	// expose the module cache
/******/ 	__webpack_require__.c = installedModules;
/******/
/******/ 	// __webpack_public_path__
/******/ 	__webpack_require__.p = "";
/******/
/******/ 	// Load entry module and return exports
/******/ 	return __webpack_require__(0);
/******/ })
/************************************************************************/
/******/ ([
/* 0 */
/***/ (function(module, exports, __webpack_require__) {

	__webpack_require__(1);
	module.exports = __webpack_require__(2);


/***/ }),
/* 1 */
/***/ (function(module, exports) {

	/**
	 * Copyright 2024 Google LLC
	 *
	 * Licensed under the Apache License, Version 2.0 (the "License");
	 * you may not use this file except in compliance with the License.
	 * You may obtain a copy of the License at
	 *
	 *     http://www.apache.org/licenses/LICENSE-2.0
	 *
	 * Unless required by applicable law or agreed to in writing, software
	 * distributed under the License is distributed on an "AS IS" BASIS,
	 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	 * See the License for the specific language governing permissions and
	 * limitations under the License.
	 */
	
	(function(p) {
	  if (!p === undefined) {
	    console.error('Pebble object not found!?');
	    return;
	  }
	
	  // Aliases:
	  p.on = p.addEventListener;
	  p.off = p.removeEventListener;
	
	  // For Android (WebView-based) pkjs, print stacktrace for uncaught errors:
	  if (typeof window !== 'undefined' && window.addEventListener) {
	    window.addEventListener('error', function(event) {
	      if (event.error && event.error.stack) {
	        console.error('' + event.error + '\n' + event.error.stack);
	      }
	    });
	  }
	
	})(Pebble);


/***/ }),
/* 2 */
/***/ (function(module, exports) {

	// src/pkjs/index.js
	
	// Definizioni chiavi AppMessage
	var KEY_SENSOR_VALUE = 0;
	var KEY_LIGHT_INDEX = 1;
	var KEY_LIGHT_NAME = 2;
	var KEY_LIGHT_STATE = 3;
	var KEY_LIGHT_ENTITY = 4;
	var KEY_TOGGLE_LIGHT = 5;
	var KEY_SENSOR_UNIT = 6;
	var KEY_SENSOR_NAME = 7;
	var KEY_CHAT_TEXT = 8;
	var KEY_CHAT_ACTIVE = 9;
	var KEY_SEND_CHAT = 10;
	var KEY_NICKNAME = 11;
	var KEY_LAUNCH_APP = 12;
	var KEY_MUSIC_TITLE = 13;
	var KEY_CONFIG_OPEN = 14;
	var KEY_GET_HISTORY = 15;
	var KEY_HISTORY_DATA = 16; // Dati campionati per il grafico
	var KEY_GLOBAL_MAX = 17;   // Valore massimo assoluto del periodo
	var KEY_GLOBAL_MIN = 18;   // Valore minimo assoluto del periodo
	var KEY_CHAT_USER_COUNT = 19;
	var KEY_CHAT_USER_INDEX = 20;
	var KEY_CHAT_USER_NAME = 21;
	
	// Configurazione Home Assistant (Assicurati che corrispondano a quelli nel file HTML)
	var haUrl = localStorage.getItem('pebble_ha_url') || ""; 
	var haToken = localStorage.getItem('pebble_ha_token') || "";
	
	var savedLights = [];
	var chatInterval = null;
	var lastChatText = null;
	var MAX_CHAT_USERS = 10;
	
	function sendLocalNickname() {
	  var nickname = localStorage.getItem('pebble_nickname');
	  if (nickname) {
	    var dict = {};
	    dict[KEY_NICKNAME] = nickname;
	    Pebble.sendAppMessage(dict, 
	      function() { console.log('Sent local nickname to Pebble.'); },
	      function(e) { console.log('Error sending local nickname to Pebble: ' + JSON.stringify(e)); }
	    );
	  }
	}
	
	function sendConfigToPebble() {
	  // Prova a recuperare l'utente reale da Home Assistant usando il token
	  if (haUrl && haToken) {
	    console.log("Fetching user from: " + haUrl + "/api/auth/current_user");
	    fetch(haUrl + "/api/auth/current_user", {
	      headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	    })
	    .then(function(response) {
	      if (response.ok) return response.json();
	      throw new Error('Network response was not ok.');
	    })
	    .then(function(data) {
	      var name = data.name || data.username;
	      if (name) {
	        console.log("Fetched user from HA: " + name);
	        var dict = {};
	        dict[KEY_NICKNAME] = name;
	        Pebble.sendAppMessage(dict, 
	          function() { console.log('Sent HA username to Pebble.'); },
	          function(e) { console.log('Error sending HA username to Pebble: ' + JSON.stringify(e)); }
	        );
	        // Aggiorna il localStorage così appare anche nella pagina di configurazione
	        localStorage.setItem('pebble_nickname', name);
	      } else {
	        sendLocalNickname();
	      }
	    })
	    .catch(function(err) {
	      console.log("Error fetching current user: " + err);
	      sendLocalNickname();
	    });
	  } else {
	    sendLocalNickname();
	  }
	}
	
	// --- Philips Hue (API locale del bridge) ---
	// Gli ID Hue sono salvati come "hue:<numero>", insieme alle entita' di Home Assistant.
	var huePairing = false;
	
	function isHueId(id) {
	  return id.indexOf('hue:') === 0;
	}
	
	// Prova in HTTP (bridge non aggiornati) e poi in HTTPS
	function hueRequest(ip, path, method, body) {
	  function attempt(scheme) {
	    var options = { method: method || 'GET' };
	    if (body) options.body = JSON.stringify(body);
	    return fetch(scheme + '://' + ip + path, options).then(function(response) {
	      if (!response.ok) throw new Error('HTTP ' + response.status);
	      return response.json();
	    });
	  }
	  return attempt('http').catch(function(httpError) {
	    return attempt('https').catch(function(httpsError) {
	      throw new Error('Bridge non raggiungibile (HTTP: ' + httpError.message + ', HTTPS: ' + httpsError.message + ')');
	    });
	  });
	}
	
	function hueApi(path, method, body) {
	  var ip = localStorage.getItem('pebble_hue_ip');
	  var user = localStorage.getItem('pebble_hue_user');
	  if (!ip || !user) return Promise.reject(new Error('Bridge Hue non associato'));
	  return hueRequest(ip, '/api/' + user + path, method, body).then(function(data) {
	    // Gli errori Hue arrivano con HTTP 200, dentro un array
	    if (Array.isArray(data) && data[0] && data[0].error) throw new Error(data[0].error.description);
	    return data;
	  });
	}
	
	// Luci e prese del bridge, nello stesso formato di Home Assistant
	function hueLights() {
	  return hueApi('/lights').then(function(data) {
	    return Object.keys(data).map(function(key) {
	      var state = data[key].state;
	      return {
	        entity_id: 'hue:' + key,
	        state: state.reachable === false ? 'offline' : (state.on ? 'on' : 'off'),
	        attributes: { friendly_name: data[key].name }
	      };
	    });
	  });
	}
	
	function toggleHueLight(entityId) {
	  var path = '/lights/' + entityId.substring(4);
	  return hueApi(path).then(function(light) {
	    return hueApi(path + '/state', 'PUT', { on: !light.state.on });
	  });
	}
	
	function findHueBridge(ip) {
	  if (ip) return Promise.resolve(ip);
	  return fetch('https://discovery.meethue.com/')
	    .then(function(response) {
	      if (!response.ok) throw new Error('Ricerca bridge fallita (HTTP ' + response.status + '): inserisci l\'IP');
	      return response.json();
	    })
	    .then(function(bridges) {
	      if (!bridges.length) throw new Error('Nessun bridge trovato: inserisci l\'IP');
	      return bridges[0].internalipaddress;
	    });
	}
	
	function setKeepAlive(active) {
	  var dict = {};
	  dict[KEY_CONFIG_OPEN] = active ? 1 : 0;
	  Pebble.sendAppMessage(dict, function() {}, function() { console.log('Err keep alive msg'); });
	}
	
	function finishPairing(message) {
	  huePairing = false;
	  localStorage.setItem('pebble_hue_status', message);
	  console.log('Hue: ' + message);
	  Pebble.showSimpleNotificationOnPebble('Philips Hue', message);
	  setKeepAlive(false);
	}
	
	// Riprova per circa 30 secondi, in attesa della pressione del pulsante sul bridge
	function pairHue(manualIp) {
	  if (huePairing) return;
	  huePairing = true;
	  setKeepAlive(true);
	  findHueBridge(manualIp).then(function(ip) {
	    var tries = 15;
	    function attempt() {
	      return hueRequest(ip, '/api', 'POST', { devicetype: 'menu_hassio#pebble' }).then(function(data) {
	        var result = data[0] || {};
	        if (result.success) {
	          localStorage.setItem('pebble_hue_ip', ip);
	          localStorage.setItem('pebble_hue_user', result.success.username);
	          finishPairing('Bridge associato. Riapri la configurazione per scegliere le luci.');
	          return;
	        }
	        // 101 = pulsante del bridge non ancora premuto
	        if (result.error && result.error.type === 101 && --tries > 0) {
	          setTimeout(function() { attempt().catch(fail); }, 2000);
	          return;
	        }
	        throw new Error(result.error && result.error.type === 101 ?
	          'Pulsante del bridge non premuto in tempo' : 'Risposta inattesa dal bridge');
	      });
	    }
	    return attempt();
	  }).catch(fail);
	
	  function fail(err) {
	    finishPairing('Associazione fallita: ' + err.message);
	  }
	}
	
	function unpairHue() {
	  localStorage.removeItem('pebble_hue_ip');
	  localStorage.removeItem('pebble_hue_user');
	  localStorage.setItem('pebble_hue_status', 'Bridge scollegato.');
	  var ids = JSON.parse(localStorage.getItem('pebble_lights_config') || '[]');
	  localStorage.setItem('pebble_lights_config', JSON.stringify(ids.filter(function(id) { return !isHueId(id); })));
	}
	
	// --- Shelly (API HTTP locale, senza autenticazione) ---
	// ID: "shelly:<ip>:<g1|g2>:<tipo>:<canale>"
	function isShellyId(id) {
	  return id.indexOf('shelly:') === 0;
	}
	
	function parseShellyId(id) {
	  var p = id.split(':');
	  var n = p.length;
	  return { host: p.slice(1, n - 3).join(':'), gen: p[n - 3], kind: p[n - 2], channel: p[n - 1] };
	}
	
	function shellyHosts() {
	  return (localStorage.getItem('pebble_shelly_ips') || '').split(/[\s,;]+/)
	    .map(function(h) { return h.replace(/^https?:\/\//i, '').replace(/\/.*$/, ''); })
	    .filter(function(h) { return h; });
	}
	
	// Con timeout, cosi' un dispositivo spento non blocca l'elenco
	function shellyGet(host, path) {
	  return new Promise(function(resolve, reject) {
	    var timer = setTimeout(function() { reject(new Error('nessuna risposta')); }, 4000);
	    fetch('http://' + host + path).then(function(response) {
	      if (response.status === 401) throw new Error('protetto da password (non supportata)');
	      if (!response.ok) throw new Error('HTTP ' + response.status);
	      return response.json();
	    }).then(function(data) {
	      clearTimeout(timer);
	      resolve(data);
	    }).catch(function(err) {
	      clearTimeout(timer);
	      reject(err);
	    });
	  });
	}
	
	function shellyEntity(host, gen, kind, channel, name, isOn) {
	  return {
	    entity_id: 'shelly:' + host + ':' + gen + ':' + kind + ':' + channel,
	    state: isOn ? 'on' : 'off',
	    attributes: { friendly_name: name }
	  };
	}
	
	// Rele' e luci di un singolo dispositivo
	function shellyDevice(host) {
	  return shellyGet(host, '/shelly').then(function(info) {
	    if (info.gen >= 2) {
	      return Promise.all([shellyGet(host, '/rpc/Shelly.GetConfig'), shellyGet(host, '/rpc/Shelly.GetStatus')])
	        .then(function(res) {
	          var config = res[0], status = res[1];
	          var device = (config.sys && config.sys.device && config.sys.device.name) || info.id || host;
	          return Object.keys(status).filter(function(key) {
	            return /^(switch|light|rgb|rgbw|cct):\d+$/.test(key);
	          }).map(function(key) {
	            var part = key.split(':');
	            var name = (config[key] && config[key].name) || device + ' ' + (Number(part[1]) + 1);
	            return shellyEntity(host, 'g2', part[0], part[1], name, status[key].output);
	          });
	        });
	    }
	    return Promise.all([shellyGet(host, '/settings'), shellyGet(host, '/status')])
	      .then(function(res) {
	        var settings = res[0], status = res[1];
	        var device = settings.name || info.type || host;
	        var list = [];
	        function add(kind, states, names) {
	          (states || []).forEach(function(state, i) {
	            var name = (names && names[i] && names[i].name) || device + ' ' + (i + 1);
	            list.push(shellyEntity(host, 'g1', kind, i, name, state.ison));
	          });
	        }
	        // In modalita' tapparella i rele' non vanno comandati singolarmente
	        if (settings.mode !== 'roller') add('relay', status.relays, settings.relays);
	        var lightKind = settings.mode === 'color' ? 'color' : (info.type === 'SHRGBW2' ? 'white' : 'light');
	        add(lightKind, status.lights, settings.lights);
	        return list;
	      });
	  });
	}
	
	// Interroga tutti gli indirizzi: chi non risponde non blocca gli altri
	function shellyLights(hosts) {
	  var errors = [], failedHosts = [];
	  return Promise.all(hosts.map(function(host) {
	    return shellyDevice(host).catch(function(err) {
	      console.log('Shelly ' + host + ': ' + err.message);
	      errors.push(host + ' ' + err.message);
	      failedHosts.push(host);
	      return [];
	    });
	  })).then(function(lists) {
	    return { list: [].concat.apply([], lists), errors: errors, failedHosts: failedHosts };
	  });
	}
	
	function toggleShelly(entityId) {
	  var t = parseShellyId(entityId);
	  if (t.gen === 'g1') return shellyGet(t.host, '/' + t.kind + '/' + t.channel + '?turn=toggle');
	  var component = { switch: 'Switch', light: 'Light', rgb: 'RGB', rgbw: 'RGBW', cct: 'CCT' }[t.kind];
	  return shellyGet(t.host, '/rpc/' + component + '.Toggle?id=' + t.channel);
	}
	
	function sendNextLight(lights, index) {
	  if (index >= lights.length) return;
	
	  var light = lights[index];
	  var dict = {};
	  dict[KEY_LIGHT_INDEX] = index;
	  dict[KEY_LIGHT_NAME] = light.attributes.friendly_name || light.entity_id;
	  dict[KEY_LIGHT_STATE] = light.state;
	  dict[KEY_LIGHT_ENTITY] = light.entity_id;
	
	  Pebble.sendAppMessage(dict, function() {
	    console.log('Sent light ' + index);
	    sendNextLight(lights, index + 1);
	  }, function(e) {
	    console.log('Error sending light ' + index + ', retrying...');
	    setTimeout(function() { sendNextLight(lights, index); }, 1000);
	  });
	}
	
	function updateLights() {
	  var ids = JSON.parse(localStorage.getItem('pebble_lights_config') || '[]');
	  if (ids.length === 0) return;
	
	  // Se una delle due sorgenti non risponde, l'altra continua a funzionare
	  function failed(source) {
	    return function(err) {
	      console.log('Error fetching lights (' + source + '): ' + err.message);
	      return [];
	    };
	  }
	
	  var needHa = ids.some(function(id) { return !isHueId(id) && !isShellyId(id); });
	  var needHue = ids.some(isHueId);
	
	  var ha = needHa && haUrl && haToken ?
	    fetch(haUrl + "/api/states", {
	      headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	    }).then(function(response) {
	      if (!response.ok) throw new Error('HTTP ' + response.status);
	      return response.json();
	    }).catch(failed('HA')) : Promise.resolve([]);
	
	  var hue = needHue ? hueLights().catch(failed('Hue')) : Promise.resolve([]);
	
	  var hosts = shellyHosts().filter(function(host) {
	    return ids.some(function(id) { return isShellyId(id) && parseShellyId(id).host === host; });
	  });
	  var shelly = shellyLights(hosts).then(function(result) { return result.list; });
	
	  Promise.all([ha, hue, shelly]).then(function(results) {
	    var names = JSON.parse(localStorage.getItem('pebble_light_names') || '{}');
	    var found = {};
	    results[0].concat(results[1], results[2]).forEach(function(e) { found[e.entity_id] = e; });
	    // L'ordine segue la configurazione, cosi' gli indici sull'orologio non cambiano
	    var list = ids.map(function(id) {
	      var e = found[id];
	      if (e) {
	        names[id] = e.attributes.friendly_name || id;
	        return e;
	      }
	      return { entity_id: id, state: 'offline', attributes: { friendly_name: names[id] || id } };
	    });
	    localStorage.setItem('pebble_light_names', JSON.stringify(names));
	    savedLights = list;
	    sendNextLight(list, 0);
	  });
	}
	
	function updateSensor() {
	  var sensorEntity = localStorage.getItem('pebble_sensor_config') || "sensor.auto_batteria_stimata";
	  fetch(haUrl + "/api/states/" + sensorEntity, {
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	  })
	  .then(function(response) {
	    if (!response.ok) {
	      throw new Error('Network response was not ok ' + response.statusText);
	    }
	    return response.json();
	  })
	  .then(function(data) {
	    var dict = {};
	    var stateWithValue = data.state;
	    var unit = data.attributes.unit_of_measurement || "";
	    var friendlyName = data.attributes.friendly_name || "";
	    if (unit) {
	      stateWithValue += " " + unit;
	    }
	    dict[KEY_SENSOR_VALUE] = stateWithValue;
	    dict[KEY_SENSOR_UNIT] = unit;
	    dict[KEY_SENSOR_NAME] = friendlyName;
	    
	    Pebble.sendAppMessage(dict, function() {
	      console.log('Sent sensor data: ' + stateWithValue);
	    }, function(e) {
	      console.log('Error sending sensor data: ' + JSON.stringify(e));
	    });
	  })
	  .catch(function(err) {
	    console.log("Error fetching sensor: " + err.message);
	  });
	}
	
	function updateHistory(durationHours = 6) {
	  var sensorEntity = localStorage.getItem('pebble_sensor_config') || "sensor.auto_batteria_stimata";
	  var now = new Date();
	
	  var end_time_ms = now.getTime();
	  var start_time_ms = end_time_ms - (durationHours * 60 * 60 * 1000); 
	
	  var start = new Date(start_time_ms);
	  var end = new Date(end_time_ms);
	  var startTimeStr = start.toISOString();
	  var endTimeStr = end.toISOString();
	
	  console.log("Fetching history for: " + sensorEntity + " from " + startTimeStr + " to " + endTimeStr);
	  fetch(haUrl + "/api/history/period/" + startTimeStr + "?filter_entity_id=" + sensorEntity + "&end_time=" + endTimeStr, {
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	  })
	  .then(function(response) {
	    if (!response.ok) throw new Error('History fetch failed');
	    return response.json();
	  })
	  .then(function(data) {
	    if (data && data[0] && data[0].length > 0) {
	      var history = data[0];
	      var values = [];
	      var global_max_val = -Infinity;
	      var global_min_val = Infinity;
	      var maxIdx = 0;
	      var minIdx = 0;
	
	      // Calcola il massimo e il minimo assoluti dall'intera cronologia
	      for (var j = 0; j < history.length; j++) {
	        var current_val = parseFloat(history[j].state);
	        if (!isNaN(current_val)) {
	          if (current_val > global_max_val) {
	            global_max_val = current_val;
	            maxIdx = j;
	          }
	          if (current_val < global_min_val) {
	            global_min_val = current_val;
	            minIdx = j;
	          }
	        }
	      }
	
	      var numPoints = Math.min(history.length, 20);
	      var bucketSize = history.length / numPoints;
	
	      for (var i = 0; i < numPoints; i++) {
	        var bucketStart = Math.floor(i * bucketSize);
	        var bucketEnd = Math.floor((i + 1) * bucketSize);
	        
	        // Cerchiamo il valore più estremo (massimo) all'interno di questo bucket
	        // per assicurarci che i picchi non vengano mai saltati dal campionamento.
	        var localMax = -Infinity;
	        var foundVal = false;
	        
	        for (var k = bucketStart; k < bucketEnd && k < history.length; k++) {
	          var v = parseFloat(history[k].state);
	          if (!isNaN(v)) {
	            if (v > localMax) localMax = v;
	            foundVal = true;
	          }
	        }
	        
	        var valToSend = foundVal ? localMax : 0;
	        values.push(Math.round(valToSend * 10));
	      }
	      var dict = {};
	      dict[KEY_HISTORY_DATA] = values.join(",");
	      dict[KEY_GLOBAL_MAX] = Math.round(global_max_val * 10);
	      dict[KEY_GLOBAL_MIN] = Math.round(global_min_val * 10);
	      Pebble.sendAppMessage(dict);
	    } else {
	      // Se non ci sono dati, invia una stringa vuota per sbloccare la UI
	      var dict = {};
	      dict[KEY_HISTORY_DATA] = "";
	      Pebble.sendAppMessage(dict);
	    }
	  })
	  .catch(function(err) { console.log("Error fetching history: " + err); });
	}
	
	function toggleLight(entityId) {
	  if (isShellyId(entityId)) {
	    toggleShelly(entityId)
	      .then(function() { setTimeout(updateLights, 1000); })
	      .catch(function(err) { console.log("Error toggling Shelly: " + err.message); });
	    return;
	  }
	  if (isHueId(entityId)) {
	    toggleHueLight(entityId)
	      .then(function() { setTimeout(updateLights, 1000); })
	      .catch(function(err) { console.log("Error toggling Hue light: " + err.message); });
	    return;
	  }
	  var domain = entityId.split('.')[0]; // light oppure switch
	  fetch(haUrl + "/api/services/" + domain + "/toggle", {
	    method: "POST",
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" },
	    body: JSON.stringify({ "entity_id": entityId })
	  })
	  .then(() => {
	    // Dopo il toggle, aggiorna lo stato
	    setTimeout(updateLights, 1000);
	  })
	  .catch(err => console.log("Error toggling light: " + err));
	}
	
	function updateChat() {
	  fetch(haUrl + "/api/states/input_text.pebble_chat", {
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	  })
	  .then(response => response.json())
	  .then(data => {
	    var currentText = data.state;
	    if (currentText !== lastChatText) {
	      lastChatText = currentText;
	      var dict = {};
	      dict[KEY_CHAT_TEXT] = currentText;
	      
	      Pebble.sendAppMessage(dict, function() {
	        console.log('Sent chat text: ' + currentText);
	      }, function(e) {
	        console.log('Error sending chat text: ' + JSON.stringify(e));
	      });
	    }
	  })
	  .catch(err => console.log("Error fetching chat: " + err));
	}
	
	function sendNextChatUser(users, index) {
	  if (index >= users.length) return;
	
	  var dict = {};
	  dict[KEY_CHAT_USER_INDEX] = index;
	  dict[KEY_CHAT_USER_NAME] = users[index];
	  Pebble.sendAppMessage(dict, function() {
	    sendNextChatUser(users, index + 1);
	  }, function(err) {
	    console.log("Error sending chat user " + index + ": " + JSON.stringify(err));
	  });
	}
	
	function sendChatUsers(users) {
	  var defaultUsers = ["Assistente", "TV"];
	  var mergedUsers = defaultUsers.slice();
	
	  users.forEach(function(user) {
	    var name = (user || "").toString().trim();
	    if (name && mergedUsers.indexOf(name) === -1) {
	      mergedUsers.push(name);
	    }
	  });
	
	  var selectedUsers = mergedUsers.slice(0, MAX_CHAT_USERS);
	  var dict = {};
	  dict[KEY_CHAT_USER_COUNT] = selectedUsers.length;
	  Pebble.sendAppMessage(dict, function() {
	    sendNextChatUser(selectedUsers, 0);
	  }, function(err) {
	    console.log("Error sending chat user count: " + JSON.stringify(err));
	  });
	}
	
	function updateChatUsers() {
	  fetch(haUrl + "/api/services/todo/get_items?return_response", {
	    method: "POST",
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" },
	    body: JSON.stringify({ "entity_id": "todo.utenti_chat" })
	  })
	  .then(function(response) {
	    if (!response.ok) throw new Error("Todo user fetch failed: " + response.status);
	    return response.json();
	  })
	  .then(function(data) {
	    var serviceResponse = data.service_response || data;
	    var todoList = serviceResponse["todo.utenti_chat"];
	    var items = Array.isArray(todoList) ? todoList : (todoList && todoList.items);
	    if (!items && data.attributes) items = data.attributes.items;
	
	    var users = [];
	    if (Array.isArray(items)) {
	      items.forEach(function(item) {
	        var name = item.summary || item.name || item.title;
	        if (name && name.trim() && users.indexOf(name.trim()) === -1) {
	          users.push(name.trim());
	        }
	      });
	    }
	    sendChatUsers(users);
	  })
	  .catch(function(err) {
	    console.log("Error fetching chat users: " + err);
	    sendChatUsers([]);
	  });
	}
	
	function sendChat(text) {
	  fetch(haUrl + "/api/services/input_text/set_value", {
	    method: "POST",
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" },
	    body: JSON.stringify({ "entity_id": "input_text.pebble_chat", "value": text })
	  })
	  .then(() => console.log("Sent chat to HA: " + text))
	  .catch(err => console.log("Error sending chat: " + err));
	}
	
	function getActiveMediaPlayer(callback) {
	  fetch(haUrl + "/api/states", {
	    headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	  })
	  .then(response => response.json())
	  .then(data => {
	    var found = null;
	    // 1. Cerca player in riproduzione
	    for (var i = 0; i < data.length; i++) {
	      if (data[i].entity_id.startsWith("media_player.") && data[i].state === 'playing') {
	        found = data[i].entity_id;
	        break;
	      }
	    }
	    // 2. Se non trovato, cerca il primo disponibile (non unavailable/off)
	    if (!found) {
	      for (var i = 0; i < data.length; i++) {
	        if (data[i].entity_id.startsWith("media_player.") && 
	            ['unavailable', 'off', 'idle'].indexOf(data[i].state) === -1) {
	          found = data[i].entity_id;
	          break;
	        }
	      }
	    }
	    // 3. Fallback sull'ultimo trovato
	    if (!found) {
	       for (var i = 0; i < data.length; i++) {
	        if (data[i].entity_id.startsWith("media_player.")) {
	          found = data[i].entity_id;
	          break;
	        }
	      }
	    }
	    
	    if (found) callback(found);
	    else console.log("No media player found.");
	  })
	  .catch(err => console.log("Error finding media player: " + err));
	}
	
	function updateMusicInfo() {
	  getActiveMediaPlayer(function(entityId) {
	    fetch(haUrl + "/api/states/" + entityId, {
	      headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" }
	    })
	    .then(response => response.json())
	    .then(data => {
	      var title = data.attributes.media_title || data.attributes.friendly_name || "No Title";
	      var artist = data.attributes.media_artist || "";
	      var text = title;
	      if (artist) text += "\n" + artist;
	      
	      var dict = {};
	      dict[KEY_MUSIC_TITLE] = text;
	      
	      Pebble.sendAppMessage(dict, function() {
	        console.log('Sent music title: ' + text);
	      }, function(e) {
	        console.log('Error sending music title: ' + JSON.stringify(e));
	      });
	    })
	    .catch(err => console.log("Error fetching music info: " + err));
	  });
	}
	
	function controlMusic(command) {
	  var service = "";
	  if (command === 'music_play_pause') service = "media_play_pause";
	  else if (command === 'music_next') service = "media_next_track";
	  else if (command === 'music_prev') service = "media_previous_track";
	  else if (command === 'volume_up') service = "volume_up";
	  else if (command === 'volume_down') service = "volume_down";
	  
	  if (service) {
	    getActiveMediaPlayer(function(entityId) {
	      fetch(haUrl + "/api/services/media_player/" + service, {
	        method: "POST",
	        headers: { "Authorization": "Bearer " + haToken, "Content-Type": "application/json" },
	        body: JSON.stringify({ "entity_id": entityId })
	      })
	      .then(() => {
	        console.log("Sent music command " + service + " to " + entityId);
	        setTimeout(updateMusicInfo, 1000);
	      })
	      .catch(err => console.log("Error sending music command: " + err));
	    });
	  }
	}
	
	Pebble.addEventListener('ready', function(e) {
	  console.log('PebbleKit JS ready!');
	  updateLights();
	  updateSensor();
	  sendConfigToPebble();
	      
	  // Aggiorna lo stato ogni 30 secondi
	  setInterval(updateLights, 30000);
	  setInterval(updateSensor, 5000);
	});
	
	Pebble.addEventListener('appmessage', function(e) {
	  var dict = e.payload;
	  if (dict[KEY_TOGGLE_LIGHT]) {
	    console.log("Toggling light: " + dict[KEY_TOGGLE_LIGHT]);
	    toggleLight(dict[KEY_TOGGLE_LIGHT]);
	  }
	
	  if (dict[KEY_CHAT_ACTIVE] !== undefined) {
	    if (dict[KEY_CHAT_ACTIVE]) {
	      console.log("Chat mode activated");
	      lastChatText = null; // Reset per inviare subito il contenuto attuale
	      updateChat();
	      updateChatUsers();
	      if (chatInterval) clearInterval(chatInterval);
	      chatInterval = setInterval(updateChat, 2000);
	    } else {
	      console.log("Chat mode deactivated");
	      if (chatInterval) clearInterval(chatInterval);
	      chatInterval = null;
	    }
	  }
	
	  if (dict[KEY_SEND_CHAT]) {
	    lastChatText = dict[KEY_SEND_CHAT]; // Aggiorna subito per evitare l'echo dal polling
	    sendChat(dict[KEY_SEND_CHAT]);
	  }
	
	  if (dict[KEY_LAUNCH_APP]) {
	    var cmd = dict[KEY_LAUNCH_APP];
	    if (cmd === 'open_music') {
	      console.log("Opening built-in Pebble Music App");
	      Pebble.openURL('pebble://app/130dd025-420a-5c9f-b02e-692d47923e90');
	    } else if (cmd === 'get_music_info') {
	      updateMusicInfo();
	    } else {
	      controlMusic(cmd);
	    }
	  }
	
	  if (dict[KEY_GET_HISTORY]) {
	    var duration = dict[KEY_GET_HISTORY];
	    updateHistory(duration);
	  }
	});
	
	function loadConfigEntities(callback) {
	  if (!haUrl || !haToken) {
	    callback([], 'URL o token non configurati');
	    return;
	  }
	
	  var currentUrl = haUrl.replace(/\/+$/, '');
	  if (!/^https?:\/\//i.test(currentUrl)) currentUrl = 'http://' + currentUrl;
	
	  fetch(currentUrl + '/api/states', {
	    headers: { 'Authorization': 'Bearer ' + haToken, 'Content-Type': 'application/json' }
	  })
	  .then(function(response) {
	    if (!response.ok) throw new Error('HTTP ' + response.status);
	    return response.json();
	  })
	  .then(function(data) {
	    var entities = data.filter(function(entity) {
	      return entity.entity_id.indexOf('light.') === 0 || entity.entity_id.indexOf('switch.') === 0 || entity.entity_id.indexOf('sensor.') === 0;
	    }).map(function(entity) {
	      var attributes = entity.attributes || {};
	      return {
	        id: entity.entity_id,
	        name: attributes.friendly_name || entity.entity_id,
	        state: entity.state,
	        unit: attributes.unit_of_measurement || ''
	      };
	    });
	    callback(entities, null);
	  })
	  .catch(function(err) {
	    console.log('Error fetching configuration entities: ' + err.message);
	    callback([], err.message);
	  });
	}
	
	function getConfigPage(options) {
	  var html = [
	    '<!DOCTYPE html>',
	    '<html>',
	    '<head>',
	    '<title>Configurazione Data</title>',
	    '<meta name="viewport" content="width=device-width, initial-scale=1">',
	    '<style>',
	    'body { font-family: sans-serif; padding: 20px; text-align: center; }',
	    'input[type="checkbox"], input[type="radio"] { width: auto; margin-right: 10px; transform: scale(1.2); }',
	    '.light-item { text-align: left; padding: 10px; border-bottom: 1px solid #eee; }',
	    'button { width: 100%; padding: 15px; background: #FF4700; color: white; border: none; border-radius: 8px; font-size: 18px; font-weight: bold; cursor: pointer; }',
	    'button:hover { background: #E04000; }',
	    '.scroll-box { background: #fafafa; border-radius: 8px; padding: 10px; max-height: 200px; overflow-y: auto; }',
	    '</style>',
	    '</head>',
	    '<body>',
	    '<form onsubmit="return false;">',
	    '<div style="margin: 20px 0;"><h3>URL Home Assistant</h3><input type="text" id="ha-url" placeholder="Es: http://192.168.1.10:8123" style="width: 100%; padding: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;" autocapitalize="off" autocorrect="off"></div>',
	    '<div style="margin: 20px 0;"><h3>Token (Long-Lived)</h3><input type="text" id="ha-token" placeholder="Es: eyJhbGci..." style="width: 100%; padding: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;" autocapitalize="off" autocorrect="off"></div>',
	    '<div style="margin: 20px 0;"><h3>Philips Hue</h3>',
	    '<p id="hue-status"></p>',
	    '<input type="text" id="hue-ip" placeholder="IP del bridge (vuoto = ricerca automatica)" style="width: 100%; padding: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;" autocapitalize="off" autocorrect="off">',
	    '<p>Tocca Associa e premi il pulsante sul bridge entro 30 secondi.</p>',
	    '<button id="hue-pair" type="button">Associa bridge Hue</button>',
	    '<button id="hue-unpair" type="button" style="margin-top: 10px; background: #666;">Scollega</button>',
	    '</div>',
	    '<div style="margin: 20px 0;"><h3>Shelly</h3>',
	    '<input type="text" id="shelly-ips" placeholder="IP, es: 192.168.1.50, 192.168.1.51" style="width: 100%; padding: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;" autocapitalize="off" autocorrect="off">',
	    '<p>Dopo aver aggiunto un IP, salva e riapri la configurazione.</p>',
	    '</div>',
	    '<div style="margin: 20px 0;"><h3>Il tuo Nickname</h3><input type="text" id="nickname" placeholder="Es: Igino" style="width: 100%; padding: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;"></div>',
	    '<div style="margin: 20px 0;"><h3>Seleziona Luci e Switch</h3><input type="text" id="light-search" placeholder="Cerca luce o switch..." style="width: 100%; padding: 10px; margin-bottom: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;" autocapitalize="off" autocorrect="off"><div id="lights-list" class="scroll-box">Caricamento luci...</div></div>',
	    '<div style="margin: 20px 0;"><h3>Seleziona Sensore (Grafico)</h3><input type="text" id="sensor-search" placeholder="Cerca sensore..." style="width: 100%; padding: 10px; margin-bottom: 10px; box-sizing: border-box; border: 1px solid #ccc; border-radius: 5px;"><div id="sensors-list" class="scroll-box">Caricamento sensori...</div></div>',
	    '<button id="save" type="button">Salva</button>',
	    '</form>',
	    '<script>',
	    'var savedConfig = ' + JSON.stringify(options).replace(/</g, '\\u003c') + ';',
	    'var entities = savedConfig.entities || [];',
	    'if (savedConfig.nickname) { document.getElementById("nickname").value = savedConfig.nickname; }',
	    'if (savedConfig.haUrl) { document.getElementById("ha-url").value = savedConfig.haUrl; }',
	    'if (savedConfig.haToken) { document.getElementById("ha-token").value = savedConfig.haToken; }',
	    'function renderEntities() {',
	    '  var lightsContainer = document.getElementById("lights-list");',
	    '  var sensorsContainer = document.getElementById("sensors-list");',
	    '  var errors = [];',
	    '  if (savedConfig.entitiesError) errors.push("Home Assistant: " + savedConfig.entitiesError);',
	    '  if (savedConfig.hueError) errors.push("Hue: " + savedConfig.hueError);',
	    '  if (savedConfig.shellyError) errors.push("Shelly: " + savedConfig.shellyError);',
	    '  var lights = entities.filter(function(entity) { return entity.id.indexOf("light.") === 0 || entity.id.indexOf("switch.") === 0 || entity.id.indexOf("hue:") === 0 || entity.id.indexOf("shelly:") === 0; });',
	    '  lightsContainer.innerHTML = "";',
	    '  if (lights.length === 0) lightsContainer.textContent = "Nessuna luce o switch trovato.";',
	    '  lights.forEach(function(light) {',
	    '    var div = document.createElement("div"); div.className = "light-item";',
	    '    var cb = document.createElement("input"); cb.type = "checkbox"; cb.value = light.id; cb.id = light.id;',
	    '    if (savedConfig.lights && savedConfig.lights.indexOf(light.id) !== -1) cb.checked = true;',
	    '    var lbl = document.createElement("label"); lbl.htmlFor = light.id; lbl.textContent = light.name;',
	    '    div.appendChild(cb); div.appendChild(lbl); lightsContainer.appendChild(div);',
	    '  });',
	    '  errors.forEach(function(text) {',
	    '    var p = document.createElement("p"); p.textContent = "Elenco non disponibile. " + text; lightsContainer.appendChild(p);',
	    '  });',
	    '  var sensors = entities.filter(function(entity) { return entity.id.indexOf("sensor.") === 0; });',
	    '  sensorsContainer.innerHTML = "";',
	    '  if (sensors.length === 0) sensorsContainer.textContent = "Nessun sensore trovato.";',
	    '  sensors.forEach(function(sensor) {',
	    '    var div = document.createElement("div"); div.className = "light-item";',
	    '    var rb = document.createElement("input"); rb.type = "radio"; rb.name = "selected_sensor"; rb.value = sensor.id; rb.id = sensor.id;',
	    '    if (savedConfig.sensor && savedConfig.sensor === sensor.id) rb.checked = true;',
	    '    var lbl = document.createElement("label"); lbl.htmlFor = sensor.id;',
	    '    lbl.textContent = sensor.name + " (" + sensor.state + sensor.unit + ")";',
	    '    div.appendChild(rb); div.appendChild(lbl); sensorsContainer.appendChild(div);',
	    '  });',
	    '}',
	    'renderEntities();',
	    'document.getElementById("shelly-ips").value = savedConfig.shellyIps || "";',
	    'document.getElementById("hue-ip").value = savedConfig.hueIp || "";',
	    'document.getElementById("hue-status").textContent = (savedConfig.huePaired ? "Associato. " : "Non associato. ") + (savedConfig.hueStatus || "");',
	    'document.getElementById("hue-unpair").style.display = savedConfig.huePaired ? "" : "none";',
	    'document.getElementById("light-search").addEventListener("input", function() {',
	    '  var filter = this.value.toLowerCase();',
	    '  var items = document.querySelectorAll("#lights-list .light-item");',
	    '  items.forEach(function(item) { item.style.display = item.textContent.toLowerCase().includes(filter) ? "" : "none"; });',
	    '});',
	    'document.getElementById("sensor-search").addEventListener("input", function() {',
	    '  var filter = this.value.toLowerCase();',
	    '  var items = document.querySelectorAll("#sensors-list .light-item");',
	    '  items.forEach(function(item) { item.style.display = item.textContent.toLowerCase().includes(filter) ? "" : "none"; });',
	    '});',
	    'function save(hueAction) {',
	    '  var btn = document.getElementById("save"); btn.textContent = "Salvataggio..."; btn.disabled = true;',
	    '  var selectedLights = []; document.querySelectorAll("#lights-list input:checked").forEach(function(cb) { selectedLights.push(cb.value); });',
	    '  var selectedSensor = document.querySelector("input[name=\'selected_sensor\']:checked"); var sensorVal = selectedSensor ? selectedSensor.value : null;',
	    '  var nickname = document.getElementById("nickname").value; var urlVal = document.getElementById("ha-url").value.trim(); if(urlVal && !urlVal.startsWith("http")) urlVal = "http://" + urlVal; urlVal = urlVal.replace(/\\/+$/, ""); var tokenVal = document.getElementById("ha-token").value.trim();',
	    '  (savedConfig.lights || []).forEach(function(id) {',
	    '    var sourceFailed = id.indexOf("hue:") === 0 ? savedConfig.hueError : savedConfig.entitiesError;',
	    '    if (id.indexOf("shelly:") === 0) sourceFailed = (savedConfig.shellyFailed || []).some(function(h) { return id.indexOf("shelly:" + h + ":") === 0; });',
	    '    if (sourceFailed && selectedLights.indexOf(id) === -1) selectedLights.push(id);',
	    '  });',
	    '  var config = { "lights": selectedLights, "sensor": sensorVal, "nickname": nickname, "haUrl": urlVal, "haToken": tokenVal, "shellyIps": document.getElementById("shelly-ips").value.trim(), "hueAction": hueAction, "hueIp": document.getElementById("hue-ip").value.trim() };',
	    '  window.location.href = "pebblejs://close#" + encodeURIComponent(JSON.stringify(config));',
	    '}',
	    'document.getElementById("save").addEventListener("click", function() { save(null); });',
	    'document.getElementById("hue-pair").addEventListener("click", function() { save("pair"); });',
	    'document.getElementById("hue-unpair").addEventListener("click", function() { save("unpair"); });',
	    '</script>',
	    '</body>',
	    '</html>'
	  ];
	  return html.join('\n');
	}
	
	Pebble.addEventListener('showConfiguration', function(e) {
	  var lights = JSON.parse(localStorage.getItem('pebble_lights_config') || '[]');
	  var sensor = localStorage.getItem('pebble_sensor_config');
	  var nickname = localStorage.getItem('pebble_nickname');
	  var haUrlConfig = localStorage.getItem('pebble_ha_url');
	  var haTokenConfig = localStorage.getItem('pebble_ha_token');
	  var options = {
	    lights: lights,
	    sensor: sensor,
	    nickname: nickname,
	    haUrl: haUrlConfig,
	    haToken: haTokenConfig
	  };
	
	  // Avvisa l'orologio che la configurazione è aperta (ferma il timer di chiusura)
	  var dict = {};
	  dict[KEY_CONFIG_OPEN] = 1;
	  Pebble.sendAppMessage(dict, function() {}, function(e) { console.log('Err config open msg'); });
	
	  console.log('Loading entities for config page...');
	  options.huePaired = !!localStorage.getItem('pebble_hue_user');
	  options.hueIp = localStorage.getItem('pebble_hue_ip');
	  options.hueStatus = localStorage.getItem('pebble_hue_status');
	
	  options.shellyIps = localStorage.getItem('pebble_shelly_ips');
	
	  loadConfigEntities(function(entities, error) {
	    options.entitiesError = error;
	
	    function toOption(suffix) {
	      return function(e) {
	        return { id: e.entity_id, name: e.attributes.friendly_name + suffix, state: e.state, unit: '' };
	      };
	    }
	
	    function open(hueEntities) {
	      shellyLights(shellyHosts()).then(function(shelly) {
	        options.shellyError = shelly.errors.join(', ');
	        options.shellyFailed = shelly.failedHosts;
	        options.entities = entities.concat(hueEntities, shelly.list.map(toOption(' (Shelly)')));
	        console.log('Opening config page...');
	        Pebble.openURL('data:text/html;charset=utf-8,' + encodeURIComponent(getConfigPage(options)));
	      });
	    }
	
	    if (!options.huePaired) return open([]);
	    hueLights().then(function(list) {
	      open(list.map(toOption(' (Hue)')));
	    }, function(err) {
	      options.hueError = err.message;
	      open([]);
	    });
	  });
	});
	
	Pebble.addEventListener('webviewclosed', function(e) {
	  console.log('Webview closed. Response: ' + e.response);
	  
	  // Avvisa l'orologio che la configurazione è chiusa (riavvia il timer)
	  var dict = {};
	  dict[KEY_CONFIG_OPEN] = 0;
	  Pebble.sendAppMessage(dict, function() {}, function(e) { console.log('Err config close msg'); });
	
	  if (e.response) {
	    var config = {};
	    try {
	      config = JSON.parse(decodeURIComponent(e.response));
	    } catch (err) {
	      console.log('Error parsing config: ' + err);
	      return;
	    }
	
	    // La data non è più usata, ma salviamo la configurazione delle luci
	    if (config.lights) {
	      localStorage.setItem('pebble_lights_config', JSON.stringify(config.lights));
	    }
	    if (config.sensor) {
	      localStorage.setItem('pebble_sensor_config', config.sensor);
	    }
	    if (config.nickname) {
	      localStorage.setItem('pebble_nickname', config.nickname);
	    }
	    if (config.haUrl) {
	      var sanitizedUrl = config.haUrl.replace(/\/+$/, "");
	      localStorage.setItem('pebble_ha_url', sanitizedUrl);
	      haUrl = sanitizedUrl;
	    }
	    if (config.haToken) {
	      localStorage.setItem('pebble_ha_token', config.haToken);
	      haToken = config.haToken;
	    }
	
	    // Salva gli IP e scarta le voci degli Shelly rimossi
	    if (config.shellyIps !== undefined) {
	      localStorage.setItem('pebble_shelly_ips', config.shellyIps);
	      var hosts = shellyHosts();
	      var kept = JSON.parse(localStorage.getItem('pebble_lights_config') || '[]').filter(function(id) {
	        return !isShellyId(id) || hosts.indexOf(parseShellyId(id).host) !== -1;
	      });
	      localStorage.setItem('pebble_lights_config', JSON.stringify(kept));
	    }
	
	    console.log('Config saved.');
	    if (config.hueAction === 'pair') pairHue(config.hueIp);
	    if (config.hueAction === 'unpair') unpairHue();
	    // Dopo aver salvato, aggiorna lo stato
	    updateLights();
	    updateSensor();
	    sendConfigToPebble();
	  }
	});


/***/ })
/******/ ]);
//# sourceMappingURL=pebble-js-app.js.map