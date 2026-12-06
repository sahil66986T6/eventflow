import React, { useEffect, useState } from 'react';
import { useSearchParams } from 'react-router-dom';
import { QrCode, CheckCircle2, Search, AlertCircle } from 'lucide-react';
import { apiFetch } from '../services/api';
import { EventItem } from '../types';
import { useToast } from '../context/ToastContext';

interface CheckInAttendee {
  registrationId: number;
  userId: number;
  attendeeName: string;
  attendeeEmail: string;
  tierName: string;
  qrCode: string;
  checkedIn: boolean;
  checkedInAt?: string;
  method?: string;
}

export const CheckInPage: React.FC = () => {
  const { showToast } = useToast();
  const [searchParams] = useSearchParams();
  const [events, setEvents] = useState<EventItem[]>([]);
  const [selectedEventId, setSelectedEventId] = useState<number>(0);
  const [attendees, setAttendees] = useState<CheckInAttendee[]>([]);
  const [qrInput, setQrInput] = useState('');
  const [search, setSearch] = useState('');
  const [lastResult, setLastResult] = useState<{ ok: boolean; text: string } | null>(null);

  useEffect(() => {
    apiFetch<{ events: EventItem[] }>('/api/events').then((res) => {
      const active = res.events.filter((e) => e.status === 'ONGOING' || e.status === 'PUBLISHED');
      setEvents(active);
      const paramId = Number(searchParams.get('eventId'));
      if (paramId && active.some((e) => e.id === paramId)) setSelectedEventId(paramId);
      else if (active.length > 0) setSelectedEventId(active[0].id);
    });
  }, []);

  const loadAttendees = async (evId: number) => {
    if (!evId) return;
    const res = await apiFetch<{ attendees: CheckInAttendee[] }>(`/api/checkin/event/${evId}`);
    setAttendees(res.attendees);
  };

  useEffect(() => {
    loadAttendees(selectedEventId);
  }, [selectedEventId]);

  const handleCheckIn = async (payload: { qrCode?: string; registrationId?: number; method: 'QR' | 'MANUAL' }) => {
    try {
      const res = await apiFetch<{ attendeeName: string; eventTitle: string; tierName: string }>('/api/checkin', {
        method: 'POST',
        body: JSON.stringify(payload),
      });
      const msg = `Checked in ${res.attendeeName} (${res.tierName}) for ${res.eventTitle}`;
      setLastResult({ ok: true, text: msg });
      showToast(msg, 'success');
      setQrInput('');
      await loadAttendees(selectedEventId);
    } catch (err) {
      const msg = err instanceof Error ? err.message : 'Check-in failed';
      setLastResult({ ok: false, text: msg });
      showToast(msg, 'error');
    }
  };

  const onQrSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    if (!qrInput.trim()) return;
    handleCheckIn({ qrCode: qrInput.trim(), method: 'QR' });
  };

  const filtered = attendees.filter(
    (a) =>
      a.attendeeName.toLowerCase().includes(search.toLowerCase()) ||
      a.attendeeEmail.toLowerCase().includes(search.toLowerCase()) ||
      a.qrCode.toLowerCase().includes(search.toLowerCase())
  );

  const checkedCount = attendees.filter((a) => a.checkedIn).length;

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Check-in Desk</h1>
        <p className="text-sm text-slate-500 dark:text-slate-400">Scan QR codes or perform manual check-in with duplicate prevention.</p>
      </div>

      <div className="grid grid-cols-1 lg:grid-cols-3 gap-6">
        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm space-y-4">
          <div className="flex items-center gap-2 text-sm font-semibold text-slate-900 dark:text-white">
            <QrCode className="w-4 h-4 text-indigo-600" /> QR Code Scanner / Entry
          </div>
          <form onSubmit={onQrSubmit} className="space-y-3">
            <input
              value={qrInput}
              onChange={(e) => setQrInput(e.target.value)}
              placeholder="Paste or scan QR token (e.g. EF-1-DEMO1021)"
              className="w-full px-3 py-2.5 text-sm font-mono rounded-lg border border-slate-200 dark:border-slate-700 bg-slate-50 dark:bg-slate-800 focus:outline-none focus:ring-2 focus:ring-indigo-500"
            />
            <button type="submit" className="w-full py-2.5 rounded-lg bg-indigo-600 hover:bg-indigo-700 text-white text-sm font-medium">
              Verify & Check In
            </button>
          </form>

          {lastResult && (
            <div className={`p-3 rounded-xl border text-xs flex items-start gap-2 ${
              lastResult.ok
                ? 'bg-emerald-50 border-emerald-200 text-emerald-800 dark:bg-emerald-950/40 dark:border-emerald-800 dark:text-emerald-200'
                : 'bg-rose-50 border-rose-200 text-rose-800 dark:bg-rose-950/40 dark:border-rose-800 dark:text-rose-200'
            }`}>
              {lastResult.ok ? <CheckCircle2 className="w-4 h-4 shrink-0 mt-0.5" /> : <AlertCircle className="w-4 h-4 shrink-0 mt-0.5" />}
              <span>{lastResult.text}</span>
            </div>
          )}
        </div>

        <div className="lg:col-span-2 bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm space-y-4">
          <div className="flex flex-col sm:flex-row sm:items-center justify-between gap-3">
            <select
              value={selectedEventId}
              onChange={(e) => setSelectedEventId(Number(e.target.value))}
              className="px-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-slate-50 dark:bg-slate-800"
            >
              {events.map((e) => (
                <option key={e.id} value={e.id}>[{e.status}] {e.title}</option>
              ))}
            </select>
            <span className="text-xs font-semibold text-indigo-600 dark:text-indigo-400">
              {checkedCount} / {attendees.length} checked in
            </span>
          </div>

          <div className="relative">
            <Search className="w-4 h-4 text-slate-400 absolute left-3 top-1/2 -translate-y-1/2" />
            <input
              value={search}
              onChange={(e) => setSearch(e.target.value)}
              placeholder="Filter attendees by name, email, or QR..."
              className="w-full pl-9 pr-3 py-2 text-sm rounded-lg border border-slate-200 dark:border-slate-700 bg-slate-50 dark:bg-slate-800"
            />
          </div>

          <div className="overflow-x-auto max-h-96 overflow-y-auto">
            <table className="w-full text-left text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-slate-800 text-slate-500">
                  <th className="py-2 pr-4 font-medium">Attendee</th>
                  <th className="py-2 pr-4 font-medium">Tier</th>
                  <th className="py-2 pr-4 font-medium">QR Code</th>
                  <th className="py-2 font-medium text-right">Action</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-100 dark:divide-slate-800">
                {filtered.map((a) => (
                  <tr key={a.registrationId}>
                    <td className="py-2.5 pr-4">
                      <p className="font-medium text-slate-900 dark:text-white">{a.attendeeName}</p>
                      <p className="text-[11px] text-slate-500">{a.attendeeEmail}</p>
                    </td>
                    <td className="py-2.5 pr-4 text-slate-600 dark:text-slate-300">{a.tierName}</td>
                    <td className="py-2.5 pr-4 font-mono text-[11px] text-slate-500">{a.qrCode}</td>
                    <td className="py-2.5 text-right">
                      {a.checkedIn ? (
                        <span className="inline-flex items-center gap-1 text-emerald-600 font-medium">
                          <CheckCircle2 className="w-3.5 h-3.5" /> {a.method}
                        </span>
                      ) : (
                        <button
                          onClick={() => handleCheckIn({ registrationId: a.registrationId, method: 'MANUAL' })}
                          className="px-2.5 py-1 rounded-md bg-indigo-600 hover:bg-indigo-700 text-white text-[11px] font-medium"
                        >
                          Manual Check-in
                        </button>
                      )}
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>
      </div>
    </div>
  );
};
