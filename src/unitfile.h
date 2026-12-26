// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QString>

namespace UnitFileUtils
{
/// Atomically replace the contents of @p path. Returns an error message, or an empty string on success.
[[nodiscard]] QString write(const QString &path, const QString &contents);

/// Write a drop-in, creating its directory if needed. Empty contents remove the drop-in.
[[nodiscard]] QString writeOverride(const QString &path, const QString &contents);
}
