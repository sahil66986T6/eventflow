import React, { useEffect, useState } from 'react';
import { QRCodeSVG } from 'qrcode.react';
import { CheckCircle2, MapPin, Calendar } from 'lucide-react';
import { apiFetch } from '../services/api';
import { Registration } from '../types';
import { StatusBadge } from '../components/StatusBadge';
import { formatDateTime } from '../components/EventCard';

export const MyTicketsPage: React.FC = () => {
  const [regs, setRegs] = useState<Registration[]>([]);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    apiFetch<{ registrations: Registration[] }>('/api/registrations/mine')
      .then((res) => setRegs(res.registrations.filter((r) => r.status === 'CONFIRMED')))
      .finally(() => setLoading(false));
  }, []);

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading QR tickets...</div>;

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">My QR Tickets</h1>
        <p className="text-sm text-slate-500 dark:text-slate-400">Present these unique QR passes at the venue check-in desk.</p>
      </div>

      {regs.length === 0 ? (
        <div className="py-14 text-center bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl text-sm text-slate-500">
          You have no active QR tickets.
        </div>
      ) : (
        <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
          {regs.map((r) => (
            <div key={r.id} className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-2xl p-6 shadow-sm flex flex-col sm:flex-row gap-5 items-center">
              <div className="p-3 bg-white rounded-xl border border-slate-200 shrink-0">
                <QRCodeSVG value={r.qrCode} size={132} level="M" />
              </div>
              <div className="flex-1 min-w-0 space-y-2 text-center sm:text-left">
                <div className="flex items-center justify-center sm:justify-start gap-2">
                  <StatusBadge status={r.eventStatus} />
                  {r.checkedIn && (
                    <span className="inline-flex items-center gap-1 px-2 py-0.5 rounded-full text-xs font-medium bg-emerald-50 text-emerald-700 border border-emerald-200">
                      <CheckCircle2 className="w-3 h-3" /> Checked In
                    </span>
                  )}
                </div>
                <h3 className="text-base font-bold text-slate-900 dark:text-white truncate">{r.eventTitle}</h3>
                <p className="text-xs font-medium text-indigo-600 dark:text-indigo-400">{r.tierName}</p>
                <div className="text-xs text-slate-500 space-y-1">
                  <p className="flex items-center justify-center sm:justify-start gap-1.5">
                    <Calendar className="w-3.5 h-3.5" /> {formatDateTime(r.startTime)}
                  </p>
                  <p className="flex items-center justify-center sm:justify-start gap-1.5">
                    <MapPin className="w-3.5 h-3.5" /> {r.venueName}
                  </p>
                </div>
                <p className="pt-1 text-[11px] font-mono text-slate-400 select-all">{r.qrCode}</p>
              </div>
            </div>
          ))}
        </div>
      )}
    </div>
  );
};
