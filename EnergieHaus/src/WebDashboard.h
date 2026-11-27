#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <esp_timer.h>
#include <sqlite3.h>

#include "DashboardPage.h"

struct SensorSnapshot {
  int gas;
  float rain;
  float temperature;
  float humidity;
  int motion;
  const char* uid;
};

// Webseite darstellen {DE525B0B-5302-40db-B23B-1DF41EA71753}.
class WebDashboard {
 public:
  void begin() {
    lock_ = xSemaphoreCreateMutex();
    if (lock_ == nullptr || sqlite3_initialize() != SQLITE_OK ||
        sqlite3_open(":memory:", &db_) != SQLITE_OK ||
        sqlite3_exec(db_,
          "PRAGMA page_size=512;"
          "CREATE TABLE samples (t INTEGER PRIMARY KEY, gas INTEGER NOT NULL,"
          " rain INTEGER NOT NULL, temperature INTEGER, humidity INTEGER,"
          " motion INTEGER NOT NULL, uid TEXT);",
          nullptr, nullptr, nullptr) != SQLITE_OK ||
        sqlite3_prepare_v2(db_, "INSERT INTO samples VALUES (?, ?, ?, ?, ?, ?, ?);", -1,
                           &insert_, nullptr) != SQLITE_OK ||
        sqlite3_prepare_v2(db_, "DELETE FROM samples WHERE t <= ?;", -1, &prune_, nullptr) != SQLITE_OK) {
      Serial.println("Dashboard: SQLite initialization failed");
      sqlite3_finalize(insert_);
      sqlite3_finalize(prune_);
      sqlite3_close(db_);
      db_ = nullptr;
    } else {
      Serial.println("Dashboard: SQLite RAM ready, period=250 ms, retention=600 s");
    }

    server_.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
      request->send(200, "text/html; charset=utf-8", dashboardPage);
    });
    server_.on("/api/history", HTTP_GET, [this](AsyncWebServerRequest* request) {
      sendHistory(request);
    });
    server_.begin();
  }

  bool sampleDue(uint32_t now) {
    // Sensorwerte lesen mit 4 Hz {39BF196D-58D9-4fb0-A9C8-75D603F35C26}.
    if (db_ == nullptr || now - lastSampleAt_ < sampleIntervalMs) {
      return false;
    }
    lastSampleAt_ += ((now - lastSampleAt_) / sampleIntervalMs) * sampleIntervalMs;
    return true;
  }

  void record(const SensorSnapshot& data) {
    const int64_t timeMs = esp_timer_get_time() / 1000;
    xSemaphoreTake(lock_, portMAX_DELAY);
    sqlite3_bind_int64(prune_, 1, timeMs - retentionMs);
    const int pruneResult = sqlite3_step(prune_);
    sqlite3_reset(prune_);
    sqlite3_bind_int64(insert_, 1, timeMs);
    sqlite3_bind_int(insert_, 2, data.gas);
    sqlite3_bind_int(insert_, 3, lroundf(data.rain * 10));
    bindReading(4, data.temperature);
    bindReading(5, data.humidity);
    sqlite3_bind_int(insert_, 6, data.motion);
    if (data.uid) {
      sqlite3_bind_text(insert_, 7, data.uid, -1, SQLITE_TRANSIENT);
    } else {
      sqlite3_bind_null(insert_, 7);
    }
    const int insertResult = sqlite3_step(insert_);
    sqlite3_reset(insert_);
    if ((pruneResult != SQLITE_DONE || insertResult != SQLITE_DONE) && !writeFailed_) {
      Serial.printf("Dashboard: SQLite write failed (%d, %d)\n", pruneResult, insertResult);
    }
    writeFailed_ = pruneResult != SQLITE_DONE || insertResult != SQLITE_DONE;
    xSemaphoreGive(lock_);
  }

 private:
  static constexpr uint32_t sampleIntervalMs = 250;
  static constexpr int64_t retentionMs = 10 * 60 * 1000;

  void bindReading(int column, float value) {
    if (isnan(value)) {
      sqlite3_bind_null(insert_, column);
    } else {
      sqlite3_bind_int(insert_, column, lroundf(value * 10));
    }
  }

  void sendHistory(AsyncWebServerRequest* request) {
    if (db_ == nullptr || xSemaphoreTake(lock_, pdMS_TO_TICKS(50)) != pdTRUE) {
      request->send(503, "application/json", "{\"error\":\"database unavailable\"}");
      return;
    }
    sqlite3_stmt* rows = nullptr;
    const char query[] =
        "SELECT t, gas, rain, temperature, humidity, motion, uid FROM samples"
        " WHERE t > ? ORDER BY t LIMIT 96;";
    if (sqlite3_prepare_v2(db_, query, -1, &rows, nullptr) != SQLITE_OK) {
      xSemaphoreGive(lock_);
      request->send(503, "application/json", "{\"error\":\"query unavailable\"}");
      return;
    }

    int64_t after = 0;
    if (const auto* param = request->getParam("after")) {
      after = strtoll(param->value().c_str(), nullptr, 10);
    }
    if (after > esp_timer_get_time() / 1000) {
      after = 0;
    }
    sqlite3_bind_int64(rows, 1, after);
    auto* response = request->beginResponseStream("application/json", 6144);
    response->addHeader("Cache-Control", "no-store");
    response->write('[');
    bool first = true;
    int result;
    while ((result = sqlite3_step(rows)) == SQLITE_ROW) {
      if (!first) {
        response->write(',');
      }
      first = false;
      response->printf("[%lld,%d,%d,", static_cast<long long>(sqlite3_column_int64(rows, 0)),
                       sqlite3_column_int(rows, 1), sqlite3_column_int(rows, 2));
      printReading(*response, rows, 3);
      response->write(',');
      printReading(*response, rows, 4);
      response->printf(",%d,", sqlite3_column_int(rows, 5));
      const auto* uid = reinterpret_cast<const char*>(sqlite3_column_text(rows, 6));
      if (uid) {
        response->printf("\"%s\"", uid);
      } else {
        response->print("null");
      }
      response->write(']');
    }
    response->write(']');
    sqlite3_finalize(rows);
    xSemaphoreGive(lock_);
    if (result != SQLITE_DONE) {
      delete response;
      request->send(503, "application/json", "{\"error\":\"query interrupted\"}");
      return;
    }
    request->send(response);
  }

  static void printReading(Print& output, sqlite3_stmt* rows, int column) {
    if (sqlite3_column_type(rows, column) == SQLITE_NULL) {
      output.print("null");
    } else {
      output.print(sqlite3_column_int(rows, column));
    }
  }

  AsyncWebServer server_{80};
  sqlite3* db_ = nullptr;
  sqlite3_stmt* insert_ = nullptr;
  sqlite3_stmt* prune_ = nullptr;
  SemaphoreHandle_t lock_ = nullptr;
  uint32_t lastSampleAt_ = 0;
  bool writeFailed_ = false;
};
