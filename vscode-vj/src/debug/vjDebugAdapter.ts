/**
 * VJ Debug Adapter
 * 
 * Entry point for the Debug Adapter Protocol (DAP) implementation.
 * This module bootstraps the debug session when VS Code starts debugging.
 */

import { VjDebugSession } from './vjDebugSession';

// Start the debug session
VjDebugSession.run(VjDebugSession);
