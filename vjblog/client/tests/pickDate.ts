import { fireEvent, screen, waitFor, within } from "@testing-library/react";

export async function pickDate(label: string, value: string) {
  const [year, month, day] = value.split("-").map(Number);
  fireEvent.click(screen.getByLabelText(label));
  const dialog = await screen.findByRole("dialog");
  const calendar = within(dialog);
  fireEvent.change(calendar.getByRole("combobox", { name: /year/i }), { target: { value: year } });
  fireEvent.change(calendar.getByRole("combobox", { name: /month/i }), { target: { value: month - 1 } });
  const name = new Date(year, month - 1, day).toLocaleString("en-US", { month: "long" });
  fireEvent.click(await calendar.findByRole("button", { name: new RegExp(`${name} ${day}(st|nd|rd|th), ${year}`) }));
  await waitFor(() => { if (dialog.isConnected) throw new Error("Date picker remained open"); });
}
