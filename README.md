<h1 align="center"><strong>XBDM (Xbox Debug Monitor)</strong></h1>

Source code for XBDM (Xbox Debug Monitor), a commonly used debugging and development tool for the Xbox 360.

Originally created by Nathan LeRoux, this fork was optimized and tweaked to fix compatibility with [OpenRPC](https://github.com/rovyn-win/OpenRPC)/JRPC2. This plugin can act as a fully functional replacement for `xbdm.xex` if you already have it in your DashLaunch.

Functions, variables and imports are at the same addresses as in Nathan's 2012 build (2.0.21076.11), so plugins that call or hook XBDM at fixed addresses work too. Build the `Release_LTCG` configuration to get this layout. The other configurations don't have it.

Licensed under the [MIT License](LICENSE).

Platform headers are supplied separately, you must acquire them if you want to compile this from source. <br>
Please read: [DEPENDENCIES.md](DEPENDENCIES.md).

<br>
<br>
<br>
<br>
<br>
<p align="center">
  <a href="https://rovyn.win">
    <img src="assets/rovynLogo.svg" width="150" alt="Rovyn Logo">
  </a>
  <br>
  <a href="https://rovyn.win">rovyn.win</a>
</p>
