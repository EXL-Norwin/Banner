#include "banner.hpp"
#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <unistd.h>
#include <cstdio>

namespace {
banner::State state;

std::string address() {
    ifaddrs* list = nullptr;
    std::string result = "Offline";
    if (getifaddrs(&list)) return result;
    for (auto a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET ||
            !(a->ifa_flags & IFF_UP) || (a->ifa_flags & IFF_LOOPBACK)) continue;
        auto ip = reinterpret_cast<sockaddr_in*>(a->ifa_addr);
        char buffer[INET_ADDRSTRLEN]{};
        if (inet_ntop(AF_INET, &ip->sin_addr, buffer, sizeof buffer)) {
            result = buffer;
            break;
        }
    }
    freeifaddrs(list);
    return result;
}

banner::State readState() {
    char host[256]{};
    bool valid = !gethostname(host, sizeof(host)-1) && g_utf8_validate(host, -1, nullptr);
    return {valid ? host : "Unknown", address(), banner::readColor("/etc/banner/color.txt")};
}

void color(cairo_t* cr, unsigned c) {
    cairo_set_source_rgb(cr, (c>>16)/255., ((c>>8)&255)/255., (c&255)/255.);
}

void paint(cairo_t* cr, const banner::State& s, int w, int h, int inset) {
    color(cr, s.color);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_fill(cr);
    color(cr, banner::foreground(s.color));
    cairo_select_font_face(cr, "sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, h * .55);
    cairo_text_extents_t size{};
    cairo_text_extents(cr, s.ip.c_str(), &size);
    double right = w - inset - size.x_advance;
    cairo_move_to(cr, right, h*.7);
    cairo_show_text(cr, s.ip.c_str());
    cairo_rectangle(cr, 0, 0, right-10, h);
    cairo_clip(cr);
    cairo_move_to(cr, inset, h*.7);
    cairo_show_text(cr, s.host.c_str());
}

bool snapshot(const banner::State& s) {
    using namespace banner;
    auto surface = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, depth);
    auto cr = cairo_create(surface);
    color(cr, 0x141f30);
    cairo_paint(cr);
    cairo_translate(cr, 0, stripY);
    paint(cr, s, width, stripHeight, 96);
    bool ok = cairo_status(cr) == CAIRO_STATUS_SUCCESS;
    cairo_destroy(cr);
    ok = ok && cairo_surface_write_to_png(surface, "Banner.tmp") == CAIRO_STATUS_SUCCESS;
    cairo_surface_destroy(surface);
    return ok && std::rename("Banner.tmp", "Banner.png") == 0;
}

void position(GtkWidget* window) {
    auto display = gtk_widget_get_display(window);
    auto monitor = gdk_display_get_primary_monitor(display);
    if (!monitor) monitor = gdk_display_get_monitor(display, 0);
    if (!monitor) return;
    GdkRectangle bounds{};
    gdk_monitor_get_geometry(monitor, &bounds);
    gtk_window_move(GTK_WINDOW(window), bounds.x, bounds.y);
    gtk_window_resize(GTK_WINDOW(window), bounds.width, banner::height);
}
}

int main(int argc, char** argv) {
    if (argc == 2) {
        std::string mode(argv[1]);
        if (mode == "--render" || mode == "--watch")
            return banner::render(mode == "--watch", readState, snapshot);
    }
    if (argc != 1) return 2;
    if (g_strcmp0(g_getenv("XDG_SESSION_TYPE"), "wayland") == 0) return 3;
    gdk_set_allowed_backends("x11");
    if (!gtk_init_check(&argc, &argv)) return 3;
    state = readState();
    auto widget = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    auto w = GTK_WINDOW(widget);
    gtk_window_set_title(w, "System Information Banner");
    gtk_window_set_decorated(w, FALSE);
    gtk_window_set_accept_focus(w, FALSE);
    gtk_window_set_keep_above(w, TRUE);
    gtk_window_set_type_hint(w, GDK_WINDOW_TYPE_HINT_DOCK);
    gtk_window_set_skip_taskbar_hint(w, TRUE);
    position(widget);
    g_signal_connect(widget, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
    g_signal_connect(widget, "draw", G_CALLBACK(+[](GtkWidget* window, cairo_t* cr, gpointer) -> gboolean {
        paint(cr, state, gtk_widget_get_allocated_width(window), banner::height, 10);
        return TRUE;
    }), nullptr);
    g_timeout_add_seconds(5, [](gpointer p) -> gboolean {
        auto next = readState();
        if (!(next == state)) {
            state = next;
            gtk_widget_queue_draw(GTK_WIDGET(p));
        }
        return G_SOURCE_CONTINUE;
    }, widget);
    gtk_widget_show_all(widget);
    gtk_main();
    return 0;
}
