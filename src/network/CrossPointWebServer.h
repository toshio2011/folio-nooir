#pragma once

#include <HalStorage.h>
#include <NetworkUdp.h>
#include <WebServer.h>
#include <WebSocketsServer.h>

#include <functional>
#include <memory>
#include <new>
#include <string>

// Structure to hold file information
struct FileInfo {
  String name;
  size_t size;
  bool isEpub;
  bool isBook;
  bool isDirectory;
};

class CrossPointWebServer {
 public:
  struct WsUploadStatus {
    bool inProgress = false;
    size_t received = 0;
    size_t total = 0;
    std::string filename;
    std::string lastCompleteName;
    size_t lastCompleteSize = 0;
    unsigned long lastCompleteAt = 0;
  };

  // Used by POST upload handler
  struct UploadState {
    HalFile file;
    String fileName;
    String path = "/";
    size_t size = 0;
    bool success = false;
    String error = "";

    // Upload write buffer - batches small writes into larger SD card operations
    // 4KB is a good balance: large enough to reduce syscall overhead, small enough
    // to keep individual write times short and avoid watchdog issues
    static constexpr size_t UPLOAD_BUFFER_SIZE = 4096;  // 4KB buffer
    // Allocate only while an upload is active. This object lives for the entire
    // web session, so an eager buffer permanently consumed 4KB of X4 heap.
    std::unique_ptr<uint8_t[]> buffer;
    size_t bufferPos = 0;

    bool ensureBuffer() {
      if (buffer) return true;
      buffer.reset(new (std::nothrow) uint8_t[UPLOAD_BUFFER_SIZE]);
      return static_cast<bool>(buffer);
    }

    void releaseBuffer() {
      buffer.reset();
      bufferPos = 0;
    }
  } upload;

  CrossPointWebServer();
  ~CrossPointWebServer();

  // Start the web server (call after WiFi is connected)
  void begin();

  // Stop the web server
  void stop();

  // Call this periodically to handle client requests
  void handleClient();

  // Check if server is running
  bool isRunning() const { return running; }

  WsUploadStatus getWsUploadStatus() const;

  // Get the port number
  uint16_t getPort() const { return port; }

 private:
  std::unique_ptr<WebServer> server = nullptr;
  std::unique_ptr<WebSocketsServer> wsServer = nullptr;
  bool running = false;
  bool stopCompleted = false;
  bool watchdogTaskRegistered = false;
  bool lastHttpClientConnected = false;
  unsigned long lastClientDiagnosticAt = 0;
  bool apMode = false;  // true when running in AP mode, false for STA mode
  uint16_t port = 80;
  uint16_t wsPort = 81;  // WebSocket port
  NetworkUDP udp;
  bool udpActive = false;

  // WebSocket upload state
  void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length);
  static void wsEventCallback(uint8_t num, WStype_t type, uint8_t* payload, size_t length);
  void abortWsUpload(const char* tag);

  // File scanning
  void scanFiles(const char* path, const std::function<void(FileInfo)>& callback) const;
  String formatFileSize(size_t bytes) const;
  bool isEpubFile(const String& filename) const;

  // Request handlers
  void handleRoot() const;
  void handleJszip() const;
  void handleNotFound() const;
  void handleStatus() const;
  void handleLibrary() const;
  void handleLibraryData() const;
  void handleLibraryCover() const;
  void handleStatsPage() const;
  void handleStatsData() const;
  void handleStatsExport() const;
  void handleGetReadingJournal() const;
  void handlePostReadingJournal();
  void handleGetBookInfo() const;
  void handlePostBookUpdate();
  void handleFileList() const;
  void handleFileListData() const;
  void handleDownload() const;
  void handleUpload(UploadState& state) const;
  void handleUploadPost(UploadState& state) const;
  void handleCreateFolder() const;
  void handleRename() const;
  void handleMove() const;
  void handleDelete() const;

  // Settings handlers
  void handleSettingsPage() const;
  void handleGetSettingsGroups() const;
  void handleGetSettings() const;
  void handlePostSettings();

  // Font management handlers
  void handleFontsPage() const;
  void handleFontList() const;
  void handleFontUpload();
  void handleFontUploadData();
  void handleFontDelete();

  // Font upload state
  struct FontUploadState {
    HalFile file;
    std::string familyName;
    std::string filePath;
    bool valid = false;
    bool magicChecked = false;
    size_t bytesWritten = 0;
    static constexpr size_t BUFFER_SIZE = 4096;
    // Font uploads are uncommon; keep this buffer out of the idle web-server
    // footprint and return it as soon as the multipart request ends.
    std::unique_ptr<uint8_t[]> buffer;
    size_t bufferPos = 0;

    bool ensureBuffer() {
      if (buffer) return true;
      buffer.reset(new (std::nothrow) uint8_t[BUFFER_SIZE]);
      return static_cast<bool>(buffer);
    }

    void releaseBuffer() {
      buffer.reset();
      bufferPos = 0;
    }
  } fontUpload;

  // OPDS server handlers
  void handleGetOpdsServers() const;
  void handlePostOpdsServer();
  void handleDeleteOpdsServer();

  // Wi-Fi credential handlers
  void handleGetWifiNetworks() const;
  void handlePostWifiNetwork();
  void handleDeleteWifiNetwork();

  // Clock/weather cache and one-shot synchronization.
  void handleGetClockWeather() const;
  void handlePostClockWeather();
  void handleToDoPage() const;
  void handleGetToDo() const;
  void handlePostToDo();
};
