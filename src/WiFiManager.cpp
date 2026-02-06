#include "WiFiManager.h"
#include "GlobalState.h"
#include "DoorController.h"
#include "BuzzerController.h"
#include <WiFi.h>
#include <ArduinoOTA.h>
#include <Update.h>

// ============================================
// WIFI & WEB SERVER
// ============================================

void setupWiFi() {
    DEBUG_PRINTLN("\n[WiFi] Connecting to WiFi...");
    DEBUG_PRINTF("[WiFi] SSID: %s\n", WIFI_SSID);
    
    // Configure static IP
    if (!WiFi.config(STATIC_IP_ADDR, GATEWAY_ADDR, SUBNET_MASK)) {
        DEBUG_PRINTLN("[WiFi] WARNING: Failed to configure static IP");
    }
    
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    unsigned long startAttempt = millis();
    // Non-blocking WiFi connection dengan yield()
    while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < WIFI_CONNECT_TIMEOUT) {
        yield();  // Biarkan ESP32 handle background tasks
        delay(100);  // Delay kecil, non-blocking
        
        // Print progress tiap 500ms
        static unsigned long lastPrint = 0;
        if (millis() - lastPrint > 500) {
            DEBUG_PRINT(".");
            lastPrint = millis();
        }
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        wifiConnected = true;
        DEBUG_PRINTLN("\n[WiFi] Connected!");
        DEBUG_PRINTF("[WiFi] IP Address: %s\n", WiFi.localIP().toString().c_str());
    } else {
        DEBUG_PRINTLN("\n[WiFi] Connection timeout - continuing offline");
        wifiConnected = false;
    }
}

void setupOTA() {
    if (!wifiConnected) return;
    
    DEBUG_PRINTLN("\n[OTA] Setting up OTA update...");
    
    // Hostname untuk identifikasi di network
    ArduinoOTA.setHostname("smart-door-lock");
    
    // Password protection
    ArduinoOTA.setPassword(OTA_PASSWORD);
    
    // Port (default 3232)
    ArduinoOTA.setPort(3232);
    
    // Callback saat OTA dimulai
    ArduinoOTA.onStart([]() {
        otaInProgress = true;
        String type;
        if (ArduinoOTA.getCommand() == U_FLASH) {
            type = "sketch";
        } else { // U_SPIFFS
            type = "filesystem";
        }
        
        DEBUG_PRINTLN("\n[OTA] Update started: " + type);
        lastEvent = "OTA update started";
        
        // Lock door saat OTA dimulai untuk keamanan
        lockDoor();
        
        // LED blink cepat selama OTA
        digitalWrite(LED_PIN, HIGH);
        
        // Buzzer indication
        playBuzzerPattern(PATTERN_ENTER_REG_MODE);
    });
    
    // Callback saat progress OTA
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        unsigned int percent = (progress / (total / 100));
        DEBUG_PRINTF("[OTA] Progress: %u%%\r", percent);
        
        // LED blink progress indication
        if (percent % 10 == 0) {
            digitalWrite(LED_PIN, !digitalRead(LED_PIN));
        }
    });
    
    // Callback saat OTA selesai
    ArduinoOTA.onEnd([]() {
        DEBUG_PRINTLN("\n[OTA] Update completed!");
        digitalWrite(LED_PIN, HIGH);
        playBuzzerPattern(PATTERN_INIT_OK);
        delay(500);
    });
    
    // Callback saat OTA error
    ArduinoOTA.onError([](ota_error_t error) {
        otaInProgress = false;
        DEBUG_PRINTF("[OTA] Error[%u]: ", error);
        
        if (error == OTA_AUTH_ERROR) {
            DEBUG_PRINTLN("Auth Failed");
            lastEvent = "OTA: Auth failed";
        } else if (error == OTA_BEGIN_ERROR) {
            DEBUG_PRINTLN("Begin Failed");
            lastEvent = "OTA: Begin failed";
        } else if (error == OTA_CONNECT_ERROR) {
            DEBUG_PRINTLN("Connect Failed");
            lastEvent = "OTA: Connect failed";
        } else if (error == OTA_RECEIVE_ERROR) {
            DEBUG_PRINTLN("Receive Failed");
            lastEvent = "OTA: Receive failed";
        } else if (error == OTA_END_ERROR) {
            DEBUG_PRINTLN("End Failed");
            lastEvent = "OTA: End failed";
        }
        
        playBuzzerPattern(PATTERN_INVALID_CARD);
    });
    
    ArduinoOTA.begin();
    
    DEBUG_PRINTLN("[OTA] OTA update enabled");
    DEBUG_PRINTF("[OTA] Hostname: smart-door-lock\n");
    DEBUG_PRINTF("[OTA] Password: %s\n", OTA_PASSWORD);
    DEBUG_PRINTLN("[OTA] Use Arduino IDE or PlatformIO for OTA upload");
}

void setupWebServer() {
    if (!wifiConnected) return;
    
    DEBUG_PRINTLN("[WEB] Setting up web server...");
    
    // Root endpoint - Dashboard
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
        String html = R"(
<!DOCTYPE html>
<html>
<head>
    <meta charset='UTF-8'>
    <meta name='viewport' content='width=device-width, initial-scale=1.0'>
    <title>Smart Door Lock</title>
    <style>
        body { font-family: Arial; margin: 20px; background: #f0f0f0; }
        .container { max-width: 800px; margin: auto; background: white; padding: 20px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }
        h1 { color: #333; border-bottom: 2px solid #007bff; padding-bottom: 10px; }
        .status { padding: 15px; margin: 10px 0; border-radius: 5px; }
        .unlocked { background: #d4edda; border-left: 4px solid #28a745; }
        .locked { background: #f8d7da; border-left: 4px solid #dc3545; }
        .info-box { background: #e7f3ff; padding: 10px; margin: 10px 0; border-radius: 5px; border-left: 4px solid #007bff; }
        table { width: 100%; border-collapse: collapse; margin: 10px 0; }
        td { padding: 8px; border-bottom: 1px solid #ddd; }
        td:first-child { font-weight: bold; width: 150px; }
        a { color: #007bff; text-decoration: none; }
        a:hover { text-decoration: underline; }
    </style>
    <script>
        setInterval(function() {
            fetch('/status').then(r => r.json()).then(data => {
                document.getElementById('door-status').textContent = data.doorStatus;
                document.getElementById('door-class').className = 'status ' + (data.doorUnlocked ? 'unlocked' : 'locked');
                document.getElementById('state').textContent = data.state;
                document.getElementById('last-card').textContent = data.lastCard;
                document.getElementById('last-event').textContent = data.lastEvent;
                document.getElementById('uptime').textContent = data.uptime;
                document.getElementById('cards').textContent = data.cardCount;
            });
        }, 1000);
    </script>
</head>
<body>
    <div class='container'>
        <h1>🔐 Smart Door Lock Dashboard</h1>
        
        <div id='door-class' class='status locked'>
            <h2>Door Status: <span id='door-status'>LOCKED</span></h2>
        </div>
        
        <div class='info-box'>
            <h3>System Information</h3>
            <table>
                <tr><td>State:</td><td id='state'>IDLE</td></tr>
                <tr><td>Last Card:</td><td id='last-card'>None</td></tr>
                <tr><td>Last Event:</td><td id='last-event'>System started</td></tr>
                <tr><td>Registered Cards:</td><td id='cards'>0</td></tr>
                <tr><td>Uptime:</td><td id='uptime'>0s</td></tr>
                <tr><td>IP Address:</td><td>)" + WiFi.localIP().toString() + R"(</td></tr>
            </table>
        </div>
        
        <div style='margin-top: 20px; background: #fff3cd; padding: 15px; border-radius: 5px; border-left: 4px solid #ffc107;'>
            <h3 style='margin-top: 0; color: #856404;'>🔄 OTA Update</h3>
            <p><strong>Hostname:</strong> smart-door-lock</p>
            <p><strong>IP Address:</strong> )" + WiFi.localIP().toString() + R"(</p>
            <p><strong>Password:</strong> admin</p>
            <p><strong>Port:</strong> 3232</p>
            <div style='margin: 15px 0;'>
                <a href='/update' style='background:#007bff; color:white; padding:10px 20px; border-radius:5px; text-decoration:none; display:inline-block;'>
                    📤 Upload Firmware via Web
                </a>
            </div>
            <p style='font-size: 0.9em; color: #856404;'>
                <strong>Upload Instructions:</strong><br>
                🌐 <strong>Web Browser:</strong> Click button above to upload .bin file<br><br>
                📱 <strong>Arduino IDE:</strong><br>
                &nbsp;&nbsp;1. Tools → Port → Network Ports → smart-door-lock<br>
                &nbsp;&nbsp;2. Upload sketch (Ctrl+U)<br><br>
                💻 <strong>PlatformIO:</strong><br>
                &nbsp;&nbsp;Terminal: <code style='background:#f0f0f0;padding:2px 5px;'>pio run -e esp32dev-ota -t upload</code><br><br>
                🔒 <em>Door akan otomatis lock saat OTA dimulai untuk keamanan.</em>
            </p>
        </div>
    </div>
</body>
</html>
        )";
        request->send(200, "text/html", html);
    });
    
    // Status API endpoint
    server.on("/status", HTTP_GET, [](AsyncWebServerRequest *request) {
        String stateStr;
        switch (currentState) {
            case STATE_IDLE: stateStr = "IDLE"; break;
            case STATE_AUTH_CHECK: stateStr = "AUTH_CHECK"; break;
            case STATE_UNLOCK: stateStr = "UNLOCK"; break;
            case STATE_REGISTRATION_MODE: stateStr = "REGISTRATION_MODE"; break;
            case STATE_ERROR: stateStr = "ERROR"; break;
        }
        
        unsigned long uptime = (millis() - systemStartTime) / 1000;
        
        String json = "{";
        json += "\"doorUnlocked\":" + String(doorUnlocked ? "true" : "false") + ",";
        json += "\"doorStatus\":\"" + String(doorUnlocked ? "UNLOCKED" : "LOCKED") + "\",";
        json += "\"state\":\"" + stateStr + "\",";
        json += "\"lastCard\":\"" + lastCardUID + "\",";
        json += "\"lastEvent\":\"" + lastEvent + "\",";
        json += "\"cardCount\":" + String(userCardCount) + ",";
        json += "\"uptime\":\"" + String(uptime) + "s\"";
        json += "}";
        
        request->send(200, "application/json", json);
    });
    
    // OTA Update Page
    server.on("/update", HTTP_GET, [](AsyncWebServerRequest *request) {
        String html = R"(
<!DOCTYPE html>
<html>
<head>
    <meta charset='UTF-8'>
    <meta name='viewport' content='width=device-width, initial-scale=1.0'>
    <title>OTA Update - Smart Door Lock</title>
    <style>
        body { font-family: Arial; margin: 20px; background: #f0f0f0; }
        .container { max-width: 600px; margin: auto; background: white; padding: 30px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }
        h1 { color: #333; border-bottom: 2px solid #007bff; padding-bottom: 10px; }
        .upload-box { background: #e7f3ff; padding: 20px; margin: 20px 0; border-radius: 5px; border-left: 4px solid #007bff; }
        input[type=file] { width: 100%; padding: 10px; margin: 10px 0; border: 2px dashed #007bff; border-radius: 5px; }
        input[type=password] { width: 100%; padding: 10px; margin: 10px 0; border: 1px solid #ddd; border-radius: 5px; box-sizing: border-box; }
        button { background: #007bff; color: white; padding: 12px 30px; border: none; border-radius: 5px; cursor: pointer; font-size: 16px; width: 100%; }
        button:hover { background: #0056b3; }
        button:disabled { background: #ccc; cursor: not-allowed; }
        .progress { width: 100%; height: 30px; background: #f0f0f0; border-radius: 5px; overflow: hidden; margin: 10px 0; display: none; }
        .progress-bar { height: 100%; background: #28a745; text-align: center; line-height: 30px; color: white; transition: width 0.3s; }
        .message { padding: 10px; margin: 10px 0; border-radius: 5px; display: none; }
        .success { background: #d4edda; border-left: 4px solid #28a745; color: #155724; }
        .error { background: #f8d7da; border-left: 4px solid #dc3545; color: #721c24; }
        .warning { background: #fff3cd; border-left: 4px solid #ffc107; color: #856404; }
        .info { background: #d1ecf1; border-left: 4px solid #0c5460; color: #0c5460; }
        a { color: #007bff; text-decoration: none; }
        a:hover { text-decoration: underline; }
        ul { line-height: 1.8; }
    </style>
</head>
<body>
    <div class='container'>
        <h1>🔄 OTA Firmware Update</h1>
        
        <div class='upload-box'>
            <h3 style='margin-top:0;'>Upload Firmware</h3>
            <form id='uploadForm'>
                <label for='password'><strong>Password:</strong></label>
                <input type='password' id='password' name='password' placeholder='Enter OTA password' required>
                
                <label for='firmware'><strong>Firmware File (.bin):</strong></label>
                <input type='file' id='firmware' name='firmware' accept='.bin' required>
                
                <button type='submit' id='uploadBtn'>Upload Firmware</button>
            </form>
            
            <div class='progress' id='progressBar'>
                <div class='progress-bar' id='progress'>0%</div>
            </div>
            
            <div id='message' class='message'></div>
        </div>
        
        <div class='warning' style='display:block;'>
            <h4 style='margin-top:0;'>⚠️ Important Notes:</h4>
            <ul>
                <li>Only upload <strong>.bin</strong> firmware files</li>
                <li>Door will <strong>auto-lock</strong> during update</li>
                <li>Do not close browser or power off ESP32</li>
                <li>Update takes ~30 seconds</li>
                <li>ESP32 will restart automatically after update</li>
            </ul>
        </div>
        
        <div style='margin-top: 20px; text-align: center;'>
            <a href='/'>← Back to Dashboard</a>
        </div>
    </div>
    
    <script>
        const form = document.getElementById('uploadForm');
        const progressBar = document.getElementById('progressBar');
        const progress = document.getElementById('progress');
        const message = document.getElementById('message');
        const uploadBtn = document.getElementById('uploadBtn');
        
        form.addEventListener('submit', async (e) => {
            e.preventDefault();
            
            const password = document.getElementById('password').value;
            const fileInput = document.getElementById('firmware');
            const file = fileInput.files[0];
            
            if (!file) {
                showMessage('Please select a firmware file', 'error');
                return;
            }
            
            if (!file.name.endsWith('.bin')) {
                showMessage('Please select a valid .bin file', 'error');
                return;
            }
            
            if (password !== 'admin') {
                showMessage('Invalid password', 'error');
                return;
            }
            
            uploadBtn.disabled = true;
            progressBar.style.display = 'block';
            message.style.display = 'none';
            
            const formData = new FormData();
            formData.append('firmware', file);
            
            try {
                const xhr = new XMLHttpRequest();
                
                xhr.upload.addEventListener('progress', (e) => {
                    if (e.lengthComputable) {
                        const percent = Math.round((e.loaded / e.total) * 100);
                        progress.style.width = percent + '%';
                        progress.textContent = percent + '%';
                    }
                });
                
                xhr.addEventListener('load', () => {
                    if (xhr.status === 200) {
                        showMessage('✅ Upload successful! ESP32 is restarting...', 'success');
                        setTimeout(() => {
                            showMessage('Waiting for ESP32 to restart...', 'info');
                            setTimeout(() => {
                                window.location.href = '/';
                            }, 10000);
                        }, 2000);
                    } else {
                        showMessage('Upload failed: ' + xhr.responseText, 'error');
                        uploadBtn.disabled = false;
                    }
                });
                
                xhr.addEventListener('error', () => {
                    showMessage('Upload failed. Please try again.', 'error');
                    uploadBtn.disabled = false;
                });
                
                xhr.open('POST', '/do-update');
                xhr.send(formData);
                
            } catch (error) {
                showMessage('Error: ' + error.message, 'error');
                uploadBtn.disabled = false;
            }
        });
        
        function showMessage(msg, type) {
            message.textContent = msg;
            message.className = 'message ' + type;
            message.style.display = 'block';
        }
    </script>
</body>
</html>
        )";
        request->send(200, "text/html", html);
    });
    
    // OTA Update Handler
    server.on("/do-update", HTTP_POST, [](AsyncWebServerRequest *request) {
        // Response after update completes
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", 
            (Update.hasError()) ? "FAIL" : "OK");
        response->addHeader("Connection", "close");
        request->send(response);
        
        // Restart ESP32
        delay(1000);
        ESP.restart();
        
    }, [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
        // Handle file upload
        if (!index) {
            DEBUG_PRINTLN("\n[WEB OTA] Update started");
            DEBUG_PRINTF("[WEB OTA] File: %s\n", filename.c_str());
            
            // Lock door for safety
            lockDoor();
            otaInProgress = true;
            lastEvent = "Web OTA update started";
            
            // Start update
            if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
                Update.printError(Serial);
                DEBUG_PRINTLN("[WEB OTA] Update begin failed");
            }
        }
        
        // Write firmware data
        if (Update.write(data, len) != len) {
            Update.printError(Serial);
        }
        
        // Show progress
        if (index % 10240 == 0) {
            DEBUG_PRINTF("[WEB OTA] Progress: %d bytes\r", index + len);
        }
        
        // Final chunk
        if (final) {
            if (Update.end(true)) {
                DEBUG_PRINTF("\n[WEB OTA] Update success: %u bytes\n", index + len);
                lastEvent = "Web OTA update completed";
            } else {
                Update.printError(Serial);
                DEBUG_PRINTLN("[WEB OTA] Update failed");
                otaInProgress = false;
                lastEvent = "Web OTA update failed";
            }
        }
    });
    
    server.begin();
    DEBUG_PRINTLN("[WEB] Web server started");
    DEBUG_PRINTF("[WEB] Dashboard: http://%s\n", WiFi.localIP().toString().c_str());
}
