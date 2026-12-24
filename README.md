# WIP EDK2 UEFI Implementation for LG G4 (based on [Nexus5XPkg](https://github.com/Dominduchami/Nexus5XPkg))

## WARNING!!!!!: THIS (for now) DOESNT WORK (correctly) ON KOREAN MODEL (F500) LG G4'S. I will try to fix the issues but only one of my relatives have a korean g4 and he's quite busy so it'll take long i guess...

## Run

Because LG Nexus 5X is really really similar to LG G4, (I wonder why...) it is possible to get UEFI by modifying memory map and framebuffer values from kernel of the G4 to adapt 5X's UEFI to G4.

## Compile
Last known good edk2 commit is 838c730fe61578847823da1b815e4c9c5ee1bed4 (thx Gus for pinning)

## Windows Notes

Windows boots fine with efi framebuffer, emmc working and some drivers loading (gpio i2c pmic touch uart). Trying to load PEP results in a bugcheck. Multicore works, there's some frequency issues.


## Framebuffer notes

The bootloader on LG G4 disables refresh, so a function to enable it again had to be implemented

## 5X and 6P Notes

I didnt have any time to remove all the things related to 5X and 6P so you might see that there is a option to compile it for 5X and 6P.

## AI Usage Notes

AI has been used on fixing the framebuffer as I did not understand a single thing about framebuffer.


## WSL Build Notes

If you checked out the EDK2 repository under Windows and build it using WSL, you will have trouble locating BaseTools Python classes due to [file case sensitive behavior changes](https://blogs.msdn.microsoft.com/commandline/2018/02/28/per-directory-case-sensitivity-and-wsl/) in WSL. Run the following PowerShell script under EDK2 directory prior to build:

	Get-ChildItem .\BaseTools\ -Directory -Recurse | Foreach-Object { fsutil.exe file setCaseSensitiveInfo $_.FullName }

You only need to run it once.

## Acknowledgements

- [WOA-Project](https://github.com/WOA-Project) for creating Lumia950XLPkg
- Gustave Monce for all the explanation and providing ACPI samples
- Minecrell for explaining how the lk2nd framebuffer refresh code worked
- Imbushuo for all the blog posts about running Windows on ARM 
- [EFIDroid Project](http://efidroid.org)
- Andrei Warkentin and his [RaspberryPiPkg](https://github.com/andreiw/RaspberryPiPkg)
- Sarah Purohit
- [Googulator](https://github.com/Googulator/)
- [Dominduchami](https://github.com/Dominduchami) for porting Lumia950XLPkg to LG Nexus 5X and helps
- [steadfasterX](https://github.com/steadfasterX) for his hard work on LG G4 and UsU bootloader unlock (rest in peace)

## License

All code except drivers in `GPLDriver` and DT in device-specific directories
are licensed under BSD 2-Clause. GPL Drivers are licensed under GPLv2 license.
