#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include "registry.h"

// Home Assistant entities as the tiles see them, and what a tile's buttons
// ask Home Assistant to do. Pure functions, so the tests need no server.
namespace Entity {

// light.kitchen, sensor.outside_temperature: lowercase domain and object id.
bool isValidId(const QString &id);

// One state from /api/states boiled down to what a tile shows:
//   id, domain, name, state, kind, on, available, and per kind
//   unit, deviceClass, brightness (0–100), dimmable, current, target,
//   minTemp, maxTemp, step, position, title, artist.
// kind is toggle, climate, cover, media, lock, action, or sensor. With the
// registry it also carries area, device, and technical (configuration,
// diagnostics, hidden, or a domain nobody switches from a dashboard);
// group marks a light that stands for several (a Hue room or zone). Text
// from Home Assistant is cut to a sane length, since it ends up in the bar.
QJsonObject simplify(const QJsonObject &state, const RegistryEntry *registry = nullptr);

// The most entities HomeView keeps from one answer. Large homes have a few
// thousand; past this the rest is only counted, never held or sorted.
constexpr int kMaxEntities = 10000;
// The whole /api/states answer, simplified, invalid ids dropped, at most
// kMaxEntities; total, if given, gets how many valid ones there were.
QJsonArray simplifyAll(const QJsonArray &states, const Registry &registry = {}, int *total = nullptr);

// Domains that are settings or plumbing rather than things in the house.
bool isTechnicalDomain(const QString &domain);

struct ServiceCall {
    QString domain;
    QString service;
    QJsonObject data;  // always holds entity_id
};

// What an action on a tile means for that entity:
//   toggle, on, off, brightness <0–100>, temperature <°>, open, close, stop,
//   playpause, next, previous, lock, unlock, run.
// Returns false with a reason in *error when the action doesn't fit.
bool resolve(const QJsonObject &entity, const QString &action, const QString &value, ServiceCall *call,
             QString *error);

// A view's layout tiles ({entity, size}) filled with the entities they
// show; a tile whose entity Home Assistant no longer has comes out as
// {id, missing: true}. Each tile carries its size, "normal" or "wide".
QJsonArray tilesFor(const QJsonArray &layoutTiles, const QJsonArray &entities);

// A few entities to start with when nothing has been laid out yet.
QStringList suggestedPopup(const QJsonArray &entities);
QStringList suggestedWindow(const QJsonArray &entities);

} // namespace Entity
