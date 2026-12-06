using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Media.Imaging;
using Microsoft.UI.Xaml.Input;
using Windows.ApplicationModel.DataTransfer;
using Windows.Storage;
using Windows.Storage.Streams;
using Windows.System;
using System.Net;
using System.Text.RegularExpressions;
namespace InstantMaterialsViewer;
public partial class App : Application
{
    Window? window;
    public App()
    {
        InitializeComponent();
    }
    protected override void OnLaunched(LaunchActivatedEventArgs args)
    {
        window = new Viewer();
        window.Activate();
    }
}
public sealed class Viewer : Window
{
    readonly Grid root = new();
    readonly Grid viewport = new();
    readonly Image image = new() {
        Stretch = Stretch.Uniform,
        HorizontalAlignment = HorizontalAlignment.Center,
        VerticalAlignment = VerticalAlignment.Top
    };
    readonly CompositeTransform transform = new();
    readonly StackPanel thumbnails = new() { Orientation = Orientation.Horizontal, Spacing = 12 };
    readonly ScrollViewer strip =
        new() {
            HorizontalScrollBarVisibility = ScrollBarVisibility.Hidden,
            VerticalScrollBarVisibility = ScrollBarVisibility.Disabled,
            HorizontalScrollMode = ScrollMode.Enabled,
            VerticalScrollMode = ScrollMode.Disabled
        };
    readonly List<BitmapImage> items = new();
    readonly TextBlock hint = new() {
        Text = "画像をここへドロップ",
        HorizontalAlignment = HorizontalAlignment.Center,
        VerticalAlignment = VerticalAlignment.Center
    };
    readonly TextBlock message = new() { HorizontalAlignment = HorizontalAlignment.Center };
    int selected = -1, generation;
    bool dragging;
    Windows.Foundation.Point previous;
    public Viewer()
    {
        Title = "Instant Materials Viewer";
        AppWindow.Resize(new Windows.Graphics.SizeInt32(1100, 800));
        root.Background = Brush(18, 20, 25);
        root.RequestedTheme = ElementTheme.Dark;
        root.AllowDrop = true;
        root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(52) });
        root.RowDefinitions.Add(new RowDefinition());
        root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(140) });
        var header = new Grid { Padding = new Thickness(12, 6, 12, 6) };
        var clear = new Button { HorizontalAlignment = HorizontalAlignment.Right };
        var clearContent = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 8 };
        clearContent.Children.Add(
            new FontIcon { Glyph = "\uE74D", Foreground = Brush(240, 75, 85) });
        clearContent.Children.Add(new TextBlock { Text = "スタックを削除" });
        clear.Content = clearContent;
        clear.Click += async (_, _) =>
        {
            var dialog = new ContentDialog
            {
                XamlRoot = root.XamlRoot,
                Title = "スタックを削除しますか？",
                Content =
                    "追加した画像をすべてスタックから削除します。元の画像ファイルは削除しません。",
                PrimaryButtonText = "削除",
                CloseButtonText = "キャンセル",
                DefaultButton = ContentDialogButton.Close
            };
            if (await dialog.ShowAsync() == ContentDialogResult.Primary)
            {
                generation++;
                items.Clear();
                thumbnails.Children.Clear();
                image.Source = null;
                selected = -1;
                hint.Visibility = Visibility.Visible;
                message.Text = "";
            }
        };
        header.Children.Add(clear);
        root.Children.Add(header);
        viewport.Children.Add(image);
        image.RenderTransform = transform;
        image.RenderTransformOrigin = new Windows.Foundation.Point(.5, 0);
        viewport.Children.Add(hint);
        Grid.SetRow(viewport, 1);
        root.Children.Add(viewport);
        viewport.SizeChanged += (_, _) => viewport.Clip = new RectangleGeometry
        {
            Rect = new Windows.Foundation.Rect(0, 0, viewport.ActualWidth, viewport.ActualHeight)
        };
        var gallery = new Grid { Background = Brush(18, 20, 25) };
        gallery.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(40) });
        gallery.ColumnDefinitions.Add(new ColumnDefinition());
        gallery.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(40) });
        strip.Content = thumbnails;
        Grid.SetColumn(strip, 1);
        gallery.Children.Add(strip);
        for (int side = 0; side < 2; side++)
        {
            bool right = side == 1;
            var arrow = new Button
            {
                Content = right ? "▶" : "◀",
                HorizontalAlignment = HorizontalAlignment.Stretch,
                VerticalAlignment = VerticalAlignment.Stretch
            };
            Grid.SetColumn(arrow, right ? 2 : 0);
            arrow.Click += (_, _) => strip.ChangeView(
                Math.Clamp(strip.HorizontalOffset + (right ? 200 : -200), 0, strip.ScrollableWidth),
                null,
                null);
            gallery.Children.Add(arrow);
        }
        foreach (bool right in new[] { false, true })
        {
            var fade = new Border
            {
                Width = 44,
                HorizontalAlignment = right ? HorizontalAlignment.Right : HorizontalAlignment.Left,
                IsHitTestVisible = false,
                Background =
                    new LinearGradientBrush
                    {
                        StartPoint = new Windows.Foundation.Point(right ? 1 : 0, 0),
                        EndPoint = new Windows.Foundation.Point(right ? 0 : 1, 0),
                        GradientStops = { new GradientStop { Color = Windows.UI.Color.FromArgb(
                                                                 255, 18, 20, 25),
                                                             Offset = 0 },
                                          new GradientStop { Color = Windows.UI.Color.FromArgb(
                                                                 0, 18, 20, 25),
                                                             Offset = 1 } }
                    }
            };
            Grid.SetColumn(fade, 1);
            gallery.Children.Add(fade);
        }
        Grid.SetRow(gallery, 2);
        root.Children.Add(gallery);
        viewport.Children.Add(message);
        message.VerticalAlignment = VerticalAlignment.Bottom;
        strip.SizeChanged += (_, _) => Center();
        strip.PointerWheelChanged += (_, e) =>
        {
            strip.ChangeView(
                Math.Clamp(strip.HorizontalOffset -
                               e.GetCurrentPoint(strip).Properties.MouseWheelDelta * 1.5,
                           0,
                           strip.ScrollableWidth),
                null,
                null);
            e.Handled = true;
        };
        root.KeyDown += (_, e) =>
        {
            if (e.Key == VirtualKey.Left || e.Key == VirtualKey.Right)
            {
                Select(selected + (e.Key == VirtualKey.Right ? 1 : -1));
                e.Handled = true;
            }
        };
        viewport.PointerWheelChanged += (_, e) =>
        {
            if (selected < 0)
                return;
            var point = e.GetCurrentPoint(image).Position;
            double oldScale = transform.ScaleX;
            double newScale = Math.Clamp(
                oldScale * Math.Exp(e.GetCurrentPoint(viewport).Properties.MouseWheelDelta * .001),
                .1,
                16);
            // RenderTransformOrigin is (.5, 0): preserve the image coordinate under the pointer.
            transform.TranslateX += (oldScale - newScale) * (point.X - image.ActualWidth * .5);
            transform.TranslateY += (oldScale - newScale) * point.Y;
            transform.ScaleX = transform.ScaleY = newScale;
            e.Handled = true;
        };
        viewport.PointerPressed += (_, e) =>
        {
            if (!e.GetCurrentPoint(viewport).Properties.IsLeftButtonPressed)
                return;
            dragging = true;
            previous = e.GetCurrentPoint(viewport).Position;
            viewport.CapturePointer(e.Pointer);
        };
        viewport.PointerMoved += (_, e) =>
        {
            if (!dragging)
                return;
            var p = e.GetCurrentPoint(viewport).Position;
            transform.TranslateX += p.X - previous.X;
            transform.TranslateY += p.Y - previous.Y;
            previous = p;
        };
        viewport.PointerReleased += (_, e) =>
        {
            dragging = false;
            viewport.ReleasePointerCaptures();
        };
        viewport.PointerCaptureLost += (_, _) => dragging = false;
        root.DragOver += (_, e) =>
        {
            e.AcceptedOperation = DataPackageOperation.Copy;
            e.Handled = true;
        };
        root.Drop += Drop;
        var deleteItem = new MenuFlyoutItem
        {
            Text = "削除",
            Icon = new SymbolIcon(Symbol.Delete)
        };
        deleteItem.Click += (_, _) => DeleteSelected();
        var contextMenu = new MenuFlyout();
        contextMenu.Items.Add(deleteItem);
        contextMenu.Opening += (_, _) => deleteItem.IsEnabled = selected >= 0;
        root.ContextFlyout = contextMenu;
        var deleteKey = new KeyboardAccelerator
        {
            Key = VirtualKey.Delete
        };
        deleteKey.Invoked += (_, e) =>
        {
            DeleteSelected();
            e.Handled = true;
        };
        root.KeyboardAccelerators.Add(deleteKey);
        Content = root;
    }
    static SolidColorBrush Brush(byte r,
                                 byte g,
                                 byte b) => new(Windows.UI.Color.FromArgb(255, r, g, b));
    void Select(int index)
    {
        if (items.Count == 0)
            return;
        selected = Math.Clamp(index, 0, items.Count - 1);
        image.Source = items[selected];
        hint.Visibility = Visibility.Collapsed;
        transform.ScaleX = transform.ScaleY = 1;
        transform.TranslateX = transform.TranslateY = 0;
        for (int i = 0; i < thumbnails.Children.Count; i++)
            ((Button)thumbnails.Children[i]).BorderBrush =
                i == selected ? Brush(100, 180, 255) : Brush(45, 48, 56);
        Center();
    }
    void DeleteSelected()
    {
        if (selected < 0 || selected >= items.Count)
            return;

        int removedIndex = selected;
        dragging = false;
        viewport.ReleasePointerCaptures();
        items.RemoveAt(removedIndex);
        thumbnails.Children.RemoveAt(removedIndex);

        if (items.Count > 0)
        {
            Select(Math.Min(removedIndex, items.Count - 1));
            return;
        }

        selected = -1;
        image.Source = null;
        transform.ScaleX = transform.ScaleY = 1;
        transform.TranslateX = transform.TranslateY = 0;
        hint.Visibility = Visibility.Visible;
        message.Text = "";
        Center();
        strip.ChangeView(0, null, null);
    }
    void Center()
    {
        double padding = Math.Max(0, (strip.ActualWidth - 100) / 2);
        thumbnails.Padding = new Thickness(padding, 12, padding, 12);
        strip.UpdateLayout();
        if (selected >= 0)
            strip.ChangeView(Math.Clamp(selected * 112, 0, strip.ScrollableWidth), null, null);
    }
    async Task Add(IRandomAccessStream stream, int token)
    {
        using (stream)
        {
            var bitmap = new BitmapImage();
            await bitmap.SetSourceAsync(stream);
            if (token != generation)
                return;
            items.Add(bitmap);
            var button =
                new Button
                {
                    Width = 100,
                    Height = 110,
                    Padding = new Thickness(0),
                    BorderThickness = new Thickness(2),
                    Content = new Image { Source = bitmap, Stretch = Stretch.Uniform }
                };
            int index = items.Count - 1;
            button.Click += (_, _) => Select(thumbnails.Children.IndexOf(button));
            thumbnails.Children.Add(button);
            Select(index);
        }
    }
    async Task Download(string url, int token)
    {
        var uri = new Uri(url);
        if (uri.Scheme != "http" && uri.Scheme != "https")
            throw new Exception("対応していない画像URLです");
        using var client = new System.Net.Http.HttpClient { Timeout = TimeSpan.FromSeconds(20) };
        using var response =
            await client.GetAsync(uri, System.Net.Http.HttpCompletionOption.ResponseHeadersRead);
        response.EnsureSuccessStatusCode();
        using var source = await response.Content.ReadAsStreamAsync();
        using var data = new InMemoryRandomAccessStream();
        byte[] buffer = new byte[81920];
        long total = 0;
        int count;
        while ((count = await source.ReadAsync(buffer)) > 0)
        {
            total += count;
            if (total > 64 * 1024 * 1024)
                throw new Exception("画像が64MBを超えています");
            await data.AsStreamForWrite().WriteAsync(buffer.AsMemory(0, count));
        }
        data.Seek(0);
        await Add(data.CloneStream(), token);
    }
    async void Drop(object sender, DragEventArgs e)
    {
        var defer = e.GetDeferral();
        int token = generation;
        try
        {
            var view = e.DataView;
            if (view.Contains(StandardDataFormats.StorageItems))
            {
                foreach (var item in await view.GetStorageItemsAsync())
                    if (item is StorageFile file)
                    {
                        try
                        {
                            await Add(await file.OpenReadAsync(), token);
                        }
                        catch
                        {
                            message.Text = "読み込めない画像が含まれています";
                        }
                    }
            }
            else if (view.Contains(StandardDataFormats.Bitmap))
            {
                var reference = await view.GetBitmapAsync();
                await Add(await reference.OpenReadAsync(), token);
            }
            else if (view.Contains(StandardDataFormats.Html))
            {
                var html = await view.GetHtmlFormatAsync();
                var match = Regex.Match(
                    html, "<img[^>]+src\\s*=\\s*[\"']([^\"']+)", RegexOptions.IgnoreCase);
                if (!match.Success)
                    throw new Exception("画像URLがありません");
                await Download(WebUtility.HtmlDecode(match.Groups[1].Value), token);
            }
            else if (view.Contains(StandardDataFormats.WebLink))
                await Download((await view.GetWebLinkAsync()).AbsoluteUri, token);
            else if (view.Contains(StandardDataFormats.Text))
                await Download((await view.GetTextAsync()).Trim(), token);
        }
        catch (Exception error)
        {
            message.Text = "画像を追加できません: " + error.Message;
        }
        finally
        {
            defer.Complete();
        }
    }
}
