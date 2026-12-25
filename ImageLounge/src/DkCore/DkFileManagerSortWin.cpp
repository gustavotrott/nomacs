/*******************************************************************************************************
 DkFileManagerSortWin.cpp
 Created on:	25.11.2026

 nomacs is a fast and small image viewer with the capability of synchronizing multiple instances

 Copyright (C) 2011-2026 nomacs authors

 This file is part of nomacs.

 nomacs is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 nomacs is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.

 *******************************************************************************************************/

#include "DkFileManagerSort.h"

#ifdef Q_OS_WIN

#include <QDir>

#include <windows.h>

#include <exdisp.h>
#include <propkey.h>
#include <propsys.h>
#include <shlobj.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace nmc
{

static DkFileManagerSortOrder toSortOrder(const SORTCOLUMN &column)
{
    const PROPERTYKEY &key = column.propkey;
    const bool ascending = column.direction != SORT_DESCENDING;

    if (IsEqualPropertyKey(key, PKEY_ItemNameDisplay))
        return DkFileManagerSortOrder::make(fileManagerName(), "name", DkSettings::sort_filename, ascending);
    if (IsEqualPropertyKey(key, PKEY_Size))
        return DkFileManagerSortOrder::make(fileManagerName(), "size", DkSettings::sort_file_size, ascending);
    if (IsEqualPropertyKey(key, PKEY_DateCreated))
        return DkFileManagerSortOrder::make(fileManagerName(), "created", DkSettings::sort_date_created, ascending);
    if (IsEqualPropertyKey(key, PKEY_DateModified))
        return DkFileManagerSortOrder::make(fileManagerName(), "modified", DkSettings::sort_date_modified, ascending);

    // the localized column title, to tell the user what is not supported
    QString title;
    ComPtr<IPropertyDescription> description;
    LPWSTR label = nullptr;
    if (SUCCEEDED(PSGetPropertyDescription(key, IID_PPV_ARGS(&description)))
        && SUCCEEDED(description->GetDisplayName(&label))) {
        title = QString::fromWCharArray(label);
        CoTaskMemFree(label);
    }
    return DkFileManagerSortOrder::makeUnsupported(fileManagerName(), title);
}

QString fileManagerName()
{
    return QStringLiteral("Explorer");
}

/**
 * Asks the Explorer window that shows dirPath, usually the one the image was opened from.
 * Without such a window the order is unknown (not_found). COM is already initialized by Qt in the GUI thread.
 **/
DkFileManagerSortOrder fileManagerSortOrder(const QString &dirPath)
{
    const QString nativePath = QDir::toNativeSeparators(QDir(dirPath).absolutePath());
    ComPtr<IShellItem> dir;
    ComPtr<IShellWindows> windows;
    if (FAILED(SHCreateItemFromParsingName(reinterpret_cast<LPCWSTR>(nativePath.utf16()), nullptr, IID_PPV_ARGS(&dir)))
        || FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&windows))))
        return {};

    DkFileManagerSortOrder result;
    long count = 0;
    windows->get_Count(&count);

    for (long i = 0; i < count; i++) {
        VARIANT index = {};
        index.vt = VT_I4;
        index.lVal = i;

        ComPtr<IDispatch> window;
        ComPtr<IServiceProvider> provider;
        ComPtr<IShellBrowser> browser;
        ComPtr<IShellView> view;
        ComPtr<IFolderView2> folderView;
        ComPtr<IShellItem> folder;
        SORTCOLUMN column = {};
        int order = 0;

        // Item() returns S_FALSE and Compare() a positive code if there is no match
        if (windows->Item(index, &window) != S_OK || FAILED(window.As(&provider))
            || FAILED(provider->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser)))
            || FAILED(browser->QueryActiveShellView(&view)) || FAILED(view.As(&folderView))
            || FAILED(folderView->GetFolder(IID_PPV_ARGS(&folder)))
            || folder->Compare(dir.Get(), SICHINT_CANONICAL | SICHINT_TEST_FILESYSPATH_IF_NOT_EQUAL, &order) != S_OK
            || FAILED(folderView->GetSortColumns(&column, 1)))
            continue;

        result = toSortOrder(column);

        // every Explorer tab is listed as a window, prefer the visible one
        HWND hwnd = nullptr;
        if (SUCCEEDED(browser->GetWindow(&hwnd)) && IsWindowVisible(hwnd))
            break;
    }

    return result;
}

}

#endif
