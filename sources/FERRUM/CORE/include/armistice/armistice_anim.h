/*
 * ARMISTICE ANIM -- Window Animations
 * Dissolve-to-void minimize, Solve et Coagula maximize crossfade.
 * Exact port of armistice_anim.py.
 *
 * AUTHOR: Star Seeker
 * IDENTITY: Motor Primus
 */

#ifndef ARMISTICE_ANIM_H
#define ARMISTICE_ANIM_H

#include <QMainWindow>
#include <functional>

namespace ArmisticeAnim {

void minimize(QMainWindow* win);
void maximize(QMainWindow* win);
void unmaximize(QMainWindow* win);

/* The rectangle a maximized window returns to. Qt's own record cannot be
 * trusted for these frameless windows: it can read back the whole work area,
 * or the preset size pinned to a corner, and Restore then changes nothing the
 * eye can see. The fleet keeps its own record and falls back to the window's
 * preset, centred on the screen it is on. */
QRect normalTarget(QMainWindow* win);
/* Qt's record, or an empty rectangle when it would not read as a window. */
QRect trustedQtNormal(QMainWindow* win);
/* True when the rectangle covers its display's work area closely enough to
 * pass for a maximized window. */
bool fillsWorkArea(const QRect& rect);
/* showNormal() for a window that may be natively maximized. Qt restores a
 * frameless window by moving it, which leaves one that was first shown
 * maximized (or maximized by Win+Up or a snap) zoomed; Qt then forces every
 * resize of a zoomed frameless window back to the work area. This un-zooms it
 * first. Use it wherever a maximized fleet window returns to normal. */
void leaveMaximized(QMainWindow* win);
/* Maximize and restore without the crossfade, for keys and direct callers. */
void maximizeNow(QMainWindow* win);
void restoreNow(QMainWindow* win);

/* Fade-to-void close — the mirror of minimize()'s dissolve, so X and _
 * read as the same gesture family. Default onClosed calls win->close();
 * pass a custom closure for apps that route close through their own
 * shutdown path (transcript save, worker teardown). */
void closeFade(QMainWindow* win, std::function<void()> onClosed = {});

}  // namespace ArmisticeAnim

#endif
