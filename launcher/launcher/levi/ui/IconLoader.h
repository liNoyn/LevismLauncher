// SPDX-License-Identifier: GPL-3.0-only
// Levism Launcher: Prism Launcher's interface on LeviLauncher's engine.

#pragma once

#include <QPixmap>
#include <QString>
#include <functional>

class QObject;

namespace Levi {

/// Downloads a picture and hands it to show, fitted into a square of size
/// pixels. When url has none, fallback is tried. show does not run after
/// context is destroyed, nor when neither address has a picture.
void loadPicture(QObject* context, const QString& url, const QString& fallback, int size, std::function<void(const QPixmap&)> show);

/// The picture of a mod's owner on GitHub, for "owner/repo".
QString ownerPicture(const QString& packageId);

}  // namespace Levi
