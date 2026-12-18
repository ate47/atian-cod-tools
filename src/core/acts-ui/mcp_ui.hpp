#pragma once

/*
 * MCP tools of the UI (category "ui"): list and open the UI tools, list, resize, close and take a screenshot of the
 * windows of the main MDI area. They are registered in the MCP server of the common library (acts_api/mcp.h) and
 * called by the http server, driven by the Qt event loop, so they run in the main thread.
 */
namespace ui3::mcp {
    /*
     * Register the tools, must be called from the main thread after the creation of the QApplication
     */
    void RegisterTools();

    /*
     * Unregister the tools, must be called before the destruction of the QApplication
     */
    void UnregisterTools();
} // namespace ui3::mcp
